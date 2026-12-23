// Copyright (c) 2017-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "Urho3D/Network/DataChannel/DataChannelConnection.h"

#include "Urho3D/Core/Context.h"
#include "Urho3D/Core/WorkQueue.h"
#include "Urho3D/IO/Log.h"
#include "Urho3D/IO/MemoryBuffer.h"
#include "Urho3D/IO/VectorBuffer.h"
#include "Urho3D/Network/DataChannel/DataChannelServer.h"

#include <rtc/candidate.hpp>
#include <rtc/description.hpp>
#include <rtc/peerconnection.hpp>
#include <rtc/websocket.hpp>

#include "Urho3D/DebugNew.h"

namespace Urho3D
{

DataChannelConnection::DataChannelConnection(Context* context)
    : NetworkConnection(context)
{
}

DataChannelConnection::~DataChannelConnection()
{
    if (state_ != NetworkConnectionState::Disconnected)
    {
        URHO3D_LOGWARNING(
            "DataChannelConnection was not properly disconnected before destruction. Forcing disconnect.");
    }

#ifndef URHO3D_PLATFORM_WEB
    // The members close the channels when the members are destroyed. A closed channel calls its callbacks.
    // The callbacks use "this", which is not valid then. Thus remove the callbacks before the members are destroyed.
    // A callback in a different thread can hold the callback lock. Then the reset waits until that callback returns.
    // The callbacks do not wait for the main thread, so the wait is short and cannot deadlock.
    for (const auto& dataChannel : dataChannels_)
    {
        if (dataChannel)
            dataChannel->resetCallbacks();
    }
    if (peer_)
        peer_->resetCallbacks();
    if (websocket_)
        websocket_->resetCallbacks();
#endif
    state_ = NetworkConnectionState::Disconnected;
}

void DataChannelConnection::RegisterObject(Context* context)
{
    context->AddAbstractReflection<DataChannelConnection>(Category_Network);
}

bool DataChannelConnection::Connect(const URL& url)
{
    if (!IsDisconnected())
    {
        URHO3D_LOGERROR("DataChannelConnection::Connect called while not in Disconnected state.");
        return false;
    }

    URL finalUrl = url;
    if (finalUrl.scheme_.empty())
        finalUrl.scheme_ = "ws"; // A well-formed URL is required in web builds
#if URHO3D_PLATFORM_WEB
    auto websocket = std::make_shared<rtc::WebSocket>();
#else
    rtc::WebSocket::Configuration config = {};
    config.disableTlsVerification = finalUrl.scheme_ == "ws";
    auto websocket = std::make_shared<rtc::WebSocket>(config);
#endif
    InitializeFromSocket(nullptr, websocket);
    websocket->open(finalUrl.ToString().data());
    return true;
}

void DataChannelConnection::Disconnect()
{
    if (state_ == NetworkConnectionState::Disconnected || state_ == NetworkConnectionState::Disconnecting)
        return;

    // The network thread can finalize before the main thread runs the "connected" task. The "disconnected" task is next.
    const auto peer = peer_;
    if (!peer)
        return;

    BaseClassName::Disconnect();

    if (state_ == NetworkConnectionState::Connecting)
    {
#ifndef URHO3D_PLATFORM_WEB
        // Each reset waits for a running callback. After this, DispatchConnected() is queued or never happens.
        // Reset the peer first, because its callback adds channels.
        peer->resetCallbacks();
        for (const auto dataChannel : dataChannels_)
        {
            if (dataChannel)
                dataChannel->onOpen(nullptr);
        }
#endif
        // A queued "connected" task must run before the disconnection. Then use the normal path.
        if (!AreAllChannelsOpen())
        {
#ifndef URHO3D_PLATFORM_WEB
            if (const auto websocket = websocket_)
                websocket->resetCallbacks();
#endif
            AbortConnect();
            return;
        }
    }
    state_ = NetworkConnectionState::Disconnecting;

#ifndef URHO3D_PLATFORM_WEB
    peer->resetCallbacks();
    peer->close();
#else
    // Web implementation is quite limited and may not call peer connection callbacks, so do everything immediately.
    AbortConnect();
#endif
}

bool DataChannelConnection::SendData(ConstByteSpan data, PacketTypeFlags type)
{
    if (state_ != NetworkConnectionState::Connected)
    {
        URHO3D_LOGDEBUG("Network message was not sent: connection is not connected.");
        return false;
    }

    const unsigned dataSize = data.size();
    if (dataSize > GetMaxMessageSize())
    {
        URHO3D_LOGERROR(
            "DataChannel tried to send {} bytes of data, which is more than max allowed {} bytes of data per message.",
            dataSize, GetMaxMessageSize());
        return false;
    }

    if (!BaseClassName::SendData(data, type))
        return false;

    if (auto* dc = dataChannels_[type].get())
    {
        if (dc->isOpen())
        {
            static_assert(sizeof(rtc::byte) == sizeof(unsigned char));
            dc->send(reinterpret_cast<const rtc::byte*>(data.data()), dataSize);
            return true;
        }
        URHO3D_LOGDEBUG("DataChannel {} is not open yet, message dropped.", (int)type);
    }
    else
    {
        URHO3D_LOGERROR("DataChannel {} is not connected!", (int)type);
        Disconnect();
    }

    return false;
}

unsigned DataChannelConnection::GetMaxMessageSize() const
{
    if (state_ != NetworkConnectionState::Connected || !dataChannels_[0])
        return 0;

#if URHO3D_PLATFORM_WEB
    return MaxNetworkPacketSize;
#else
    return static_cast<unsigned>(dataChannels_[0]->maxMessageSize());
#endif
}

void DataChannelConnection::SetPortRange(unsigned begin, unsigned end)
{
    portRangeBegin_ = begin;
    portRangeEnd_ = end;
}

bool DataChannelConnection::AreAllChannelsOpen() const
{
    for (const auto& dataChannel : dataChannels_)
    {
        if (!dataChannel || !dataChannel->isOpen())
            return false;
    }
    return true;
}

void DataChannelConnection::InitializeWithWebSocket(std::shared_ptr<rtc::WebSocket> ws, DataChannelServer* server)
{
    InitializeFromSocket(server, ws);
}

void DataChannelConnection::OnDataChannelConnected(int index)
{
    // Web builds may call this callback multiple times for an already open datachannel!
    if (state_ == NetworkConnectionState::Connected)
        return;

    if (!AreAllChannelsOpen())
        return;

#ifndef URHO3D_PLATFORM_WEB
    if (peer_->remoteAddress().has_value())
        address_ = peer_->remoteAddress().value().c_str();
#endif

    // Signaling server connection is no longer needed.
    // The main thread can disconnect immediately after the dispatch, so read the members before it.
    const auto websocket = std::move(websocket_);
    auto* server = static_cast<DataChannelServer*>(GetServer());

#ifndef URHO3D_PLATFORM_WEB
    // The task also keeps the WebSocket alive. Its destructor waits for a running callback, which can wait for this thread.
    if (websocket)
        context_->GetSubsystem<WorkQueue>()->RunTaskOnMainThread([websocket] { websocket->resetCallbacks(); });
#endif

    DispatchConnected();

    if (server)
        server->DispatchConnected(SharedPtr<DataChannelConnection>(this));

    if (websocket)
        websocket->close();
}

void DataChannelConnection::OnDataChannelDisconnected(int index)
{
    // Web builds may call this callback multiple times for an already open datachannel!
    // The peer is null after the finalization. Do not finalize again while the main thread processes the dispatch.
    if (state_ == NetworkConnectionState::Disconnected || !peer_)
        return;

    state_ = NetworkConnectionState::Disconnecting;

#ifndef URHO3D_PLATFORM_WEB
    if (dataChannels_[index])
        dataChannels_[index]->resetCallbacks();
#endif
    dataChannels_[index] = nullptr;
    for (int i = 0; i < URHO3D_ARRAYSIZE(dataChannels_); i++)
    {
        if (dataChannels_[i] && state_ != NetworkConnectionState::Connecting)
            return;
    }

    // All data channels were closed, finalize disconnect.
    SharedPtr<DataChannelConnection> self(this); // Keep self alive during disconnect
    const SharedPtr<NetworkServer> server(GetServer());
    SetServer(nullptr);

    // Reset the peer first. The "closed" callback of the WebSocket must not finalize again.
    peer_ = nullptr;
    if (const auto websocket = std::move(websocket_))
    {
        websocket->close();
#ifndef URHO3D_PLATFORM_WEB
        // The reset waits for a running callback, and that callback can wait for this thread. The main thread can wait.
        context_->GetSubsystem<WorkQueue>()->RunTaskOnMainThread([websocket] { websocket->resetCallbacks(); });
#endif
    }

    // Dispatch last. A handler can call Connect(), which sets the members again.
    DispatchDisconnected();
    if (server)
        static_cast<DataChannelServer*>(server.Get())->DispatchDisconnected(self);
}

void DataChannelConnection::AbortConnect()
{
    const auto peer = peer_;
    if (!peer)
        return;

#ifndef URHO3D_PLATFORM_WEB
    // Reset all callbacks before the close. The close calls them in a different thread, which must not finalize too.
    peer->resetCallbacks();
    for (const auto dataChannel : dataChannels_)
    {
        if (dataChannel)
            dataChannel->resetCallbacks();
    }
    peer->close();
#endif
    for (int i = 1; i < URHO3D_ARRAYSIZE(dataChannels_); i++)
        dataChannels_[i] = nullptr;

    // Channel 0 is the last one, so this call finalizes the disconnection.
    OnDataChannelDisconnected(0);
}

void DataChannelConnection::InitializeFromSocket(DataChannelServer* server, std::shared_ptr<rtc::WebSocket> websocket)
{
    SetServer(server);
    state_ = NetworkConnectionState::Connecting;
    websocket_ = websocket;

    // Configure WebRTC peer connection with ICE servers for NAT traversal
    rtc::Configuration config = {};
    for (const auto& url : iceServers_)
        config.iceServers.emplace_back(std::string(url.c_str()));
#ifndef URHO3D_PLATFORM_WEB
    config.portRangeBegin = portRangeBegin_;
    config.portRangeEnd = portRangeEnd_;
    config.enableIceUdpMux = enableIceUdpMux_;
    config.iceTransportPolicy = iceTransportPolicy_;
    if (!bindAddress_.empty())
        config.bindAddress = std::string(bindAddress_.c_str());
    if (mtu_ > 0)
        config.mtu = mtu_;
#endif
    peer_ = std::make_shared<rtc::PeerConnection>(config);
    peer_->onLocalDescription([this](rtc::Description desc)
    {
        VectorBuffer msg;
        msg.WriteString(desc.typeString());
        msg.WriteString(std::string(desc));
        if (websocket_)
            websocket_->send(reinterpret_cast<const std::byte*>(msg.GetData()), msg.GetSize());
        // URHO3D_LOGDEBUG("onLocalDescription: type={}, sdp={}", desc.typeString(), std::string(desc));
    });
    peer_->onLocalCandidate([this](rtc::Candidate candidate)
    {
        VectorBuffer msg;
        msg.WriteString("candidate");
        msg.WriteString(std::string(candidate));
        msg.WriteString(candidate.mid());
        if (websocket_)
            websocket_->send(reinterpret_cast<const std::byte*>(msg.GetData()), msg.GetSize());
        // URHO3D_LOGDEBUG("onLocalCandidate: type=candidate, mid={}, sdp={}", candidate.mid(), std::string(candidate));
    });

    // Server initializes data channels
    if (server != nullptr)
    {
        using namespace std::chrono_literals;
        dataChannels_[PacketType::UnreliableUnordered] =
            peer_->createDataChannel("uu", {{rtc::Reliability::Type::Rexmit, true, 0}});
        dataChannels_[PacketType::Reliable] =
            peer_->createDataChannel("ru", {{rtc::Reliability::Type::Reliable, true}});
        dataChannels_[PacketType::Ordered] =
            peer_->createDataChannel("uo", {{rtc::Reliability::Type::Rexmit, false, 0}});
        dataChannels_[PacketType::ReliableOrdered] =
            peer_->createDataChannel("ro", {{rtc::Reliability::Type::Reliable, false}});
        for (int i = 0; i < URHO3D_ARRAYSIZE(dataChannels_); i++)
        {
            auto& dc = dataChannels_[i];
            dc->onOpen(std::bind(&DataChannelConnection::OnDataChannelConnected, this, i));
            dc->onClosed(std::bind(&DataChannelConnection::OnDataChannelDisconnected, this, i));
            dc->onMessage([this](const rtc::binary& data)
            {
                const ConstByteSpan message(reinterpret_cast<const unsigned char*>(data.data()),
                    static_cast<ConstByteSpan::index_type>(data.size()));
                DispatchDataReceived(message);
            }, [](rtc::string) {});
        }
    }

    peer_->onDataChannel([this, isServer = server != nullptr](std::shared_ptr<rtc::DataChannel> dc)
    {
        PacketTypeFlags packetType = {};
        if (dc->reliability().type == rtc::Reliability::Type::Reliable)
            packetType |= PacketType::Reliable;
        if (!dc->reliability().unordered)
            packetType |= PacketType::Ordered;

        // Only the server creates the channels, one for each type. The other side cannot add more.
        if (isServer || dataChannels_[packetType])
        {
            URHO3D_LOGWARNING("Unexpected data channel '{}' is closed", dc->label().c_str());
            dc->close();
            return;
        }

        dataChannels_[packetType] = dc;
        dc->onOpen(std::bind(&DataChannelConnection::OnDataChannelConnected, this, packetType));
        dc->onClosed(std::bind(&DataChannelConnection::OnDataChannelDisconnected, this, packetType));
        dc->onMessage([this](const rtc::binary& data)
        {
            const ConstByteSpan message(reinterpret_cast<const unsigned char*>(data.data()),
                static_cast<ConstByteSpan::index_type>(data.size()));
            DispatchDataReceived(message);
        }, [](rtc::string) {});
    });
    websocket->onMessage([this](rtc::binary data)
    {
        // The connection can be finalized in a different thread.
        const auto peer = peer_;
        if (!peer)
            return;

        MemoryBuffer msg(data.data(), static_cast<unsigned>(data.size()));
        ea::string type = msg.ReadString();
        if (type == "offer" || type == "answer")
        {
            ea::string sdp = msg.ReadString();
            peer->setRemoteDescription(rtc::Description(sdp.c_str(), type.c_str()));
            // URHO3D_LOGDEBUG("setRemoteDescription: type={}, sdp={}", type.c_str(), sdp.c_str());
        }
        else if (type == "candidate")
        {
            auto sdp = msg.ReadString();
            auto mid = msg.ReadString();
            peer->addRemoteCandidate(rtc::Candidate(sdp.c_str(), mid.c_str()));
            // URHO3D_LOGDEBUG("setRemoteDescription: type={}, mid={}, sdp={}", type.c_str(), mid.c_str(), sdp.c_str());
        }
    }, [](rtc::string) {});
    websocket->onClosed([this]()
    {
        // The other side left before the connection opened. Without signaling, the connection never opens.
        const auto peer = peer_;
        if (peer && peer->state() != rtc::PeerConnection::State::Connected)
        {
            URHO3D_LOGDEBUG("Websocket is closed before the connection opened.");
            AbortConnect();
        }
    });
}

} // namespace Urho3D
