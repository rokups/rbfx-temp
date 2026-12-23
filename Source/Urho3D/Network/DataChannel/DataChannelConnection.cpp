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
    // The reset waits for a callback that can lock the mutex. Thus copy the pointer and reset without the lock.
    for (int i = 0; i < URHO3D_ARRAYSIZE(dataChannels_); i++)
    {
        if (const auto dataChannel = GetDataChannel(i))
            dataChannel->resetCallbacks();
    }
    if (const auto peer = GetPeer())
        peer->resetCallbacks();
    if (const auto websocket = GetWebSocket())
        websocket->resetCallbacks();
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
    const auto peer = GetPeer();
    if (!peer)
        return;

    BaseClassName::Disconnect();

    if (state_ == NetworkConnectionState::Connecting)
    {
#ifndef URHO3D_PLATFORM_WEB
        // Each reset waits for a running callback. After this, DispatchConnected() is queued or never happens.
        // Reset the peer first, because its callback adds channels.
        peer->resetCallbacks();
        for (int i = 0; i < URHO3D_ARRAYSIZE(dataChannels_); i++)
        {
            if (const auto dataChannel = GetDataChannel(i))
                dataChannel->onOpen(nullptr);
        }
#endif
        // A queued "connected" task must run before the disconnection. Then use the normal path.
        if (!AreAllChannelsOpen())
        {
#ifndef URHO3D_PLATFORM_WEB
            if (const auto websocket = GetWebSocket())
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

    if (const auto dc = GetDataChannel(type))
    {
        if (dc->isOpen())
        {
            static_assert(sizeof(rtc::byte) == sizeof(unsigned char));
            // The channel can close in a different thread after the check.
            try
            {
                dc->send(reinterpret_cast<const rtc::byte*>(data.data()), dataSize);
                return true;
            }
            catch (const std::exception& e)
            {
                URHO3D_LOGDEBUG("DataChannel {} failed to send: {}", (int)type, e.what());
                return false;
            }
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
    const auto dataChannel = GetDataChannel(0);
    if (state_ != NetworkConnectionState::Connected || !dataChannel)
        return 0;

#if URHO3D_PLATFORM_WEB
    return MaxNetworkPacketSize;
#else
    return static_cast<unsigned>(dataChannel->maxMessageSize());
#endif
}

void DataChannelConnection::SetPortRange(unsigned begin, unsigned end)
{
    portRangeBegin_ = begin;
    portRangeEnd_ = end;
}

std::shared_ptr<rtc::PeerConnection> DataChannelConnection::GetPeer() const
{
    MutexLock lock(channelMutex_);
    return peer_;
}

std::shared_ptr<rtc::WebSocket> DataChannelConnection::GetWebSocket() const
{
    MutexLock lock(channelMutex_);
    return websocket_;
}

std::shared_ptr<rtc::DataChannel> DataChannelConnection::GetDataChannel(int index) const
{
    MutexLock lock(channelMutex_);
    return dataChannels_[index];
}

void DataChannelConnection::SendSignal(const VectorBuffer& message) const
{
    const auto websocket = GetWebSocket();
    if (!websocket)
        return;

    try
    {
        websocket->send(reinterpret_cast<const std::byte*>(message.GetData()), message.GetSize());
    }
    catch (const std::exception& e)
    {
        URHO3D_LOGDEBUG("Failed to send a signaling message: {}", e.what());
    }
}

bool DataChannelConnection::AreAllChannelsOpen() const
{
    MutexLock lock(channelMutex_);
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
    if (const auto peer = GetPeer())
    {
        if (const auto address = peer->remoteAddress())
            address_ = address->c_str();
    }
#endif

    // Signaling server connection is no longer needed.
    // The main thread can disconnect immediately after the dispatch, so read the members before it.
    std::shared_ptr<rtc::WebSocket> websocket;
    {
        MutexLock lock(channelMutex_);
        websocket = std::move(websocket_);
    }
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
    // Move the members out under the lock. Then only one thread finalizes the disconnection.
    // Use and destroy the objects without the lock, because these operations can wait for a callback.
    std::shared_ptr<rtc::DataChannel> dataChannel;
    std::shared_ptr<rtc::PeerConnection> peer;
    std::shared_ptr<rtc::WebSocket> websocket;
    bool finalize = true;
    {
        MutexLock lock(channelMutex_);

        // Web builds may call this callback multiple times for an already open datachannel!
        // The peer is null after the finalization. Do not finalize again while the main thread processes the dispatch.
        if (state_ == NetworkConnectionState::Disconnected || !peer_)
            return;

        state_ = NetworkConnectionState::Disconnecting;

        dataChannel = std::move(dataChannels_[index]);
        for (const auto& otherChannel : dataChannels_)
        {
            if (otherChannel && state_ != NetworkConnectionState::Connecting)
                finalize = false;
        }

        if (finalize)
        {
            peer = std::move(peer_);
            websocket = std::move(websocket_);
        }
    }

#ifndef URHO3D_PLATFORM_WEB
    if (dataChannel)
        dataChannel->resetCallbacks();
#endif
    dataChannel = nullptr;
    if (!finalize)
        return;

    // All data channels were closed, finalize disconnect.
    SharedPtr<DataChannelConnection> self(this); // Keep self alive during disconnect
    const SharedPtr<NetworkServer> server(GetServer());
    SetServer(nullptr);

    // Destroy the peer first. The "closed" callback of the WebSocket must not finalize again.
    peer = nullptr;
    if (websocket)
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
    const auto peer = GetPeer();
    if (!peer)
        return;

#ifndef URHO3D_PLATFORM_WEB
    // Reset all callbacks before the close. The close calls them in a different thread, which must not finalize too.
    peer->resetCallbacks();
    for (int i = 0; i < URHO3D_ARRAYSIZE(dataChannels_); i++)
    {
        if (const auto dataChannel = GetDataChannel(i))
            dataChannel->resetCallbacks();
    }
    peer->close();
#endif
    for (int i = 1; i < URHO3D_ARRAYSIZE(dataChannels_); i++)
    {
        std::shared_ptr<rtc::DataChannel> dataChannel;
        MutexLock lock(channelMutex_);
        dataChannel.swap(dataChannels_[i]); // Destroyed after the unlock
    }

    // Channel 0 is the last one, so this call finalizes the disconnection.
    OnDataChannelDisconnected(0);
}

void DataChannelConnection::InitializeFromSocket(DataChannelServer* server, std::shared_ptr<rtc::WebSocket> websocket)
{
    SetServer(server);
    state_ = NetworkConnectionState::Connecting;
    {
        MutexLock lock(channelMutex_);
        websocket_ = websocket;
    }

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
    const auto peerConnection = std::make_shared<rtc::PeerConnection>(config);
    {
        MutexLock lock(channelMutex_);
        peer_ = peerConnection;
    }
    peerConnection->onLocalDescription([this](rtc::Description desc)
    {
        VectorBuffer msg;
        msg.WriteString(desc.typeString());
        msg.WriteString(std::string(desc));
        SendSignal(msg);
        // URHO3D_LOGDEBUG("onLocalDescription: type={}, sdp={}", desc.typeString(), std::string(desc));
    });
    peerConnection->onLocalCandidate([this](rtc::Candidate candidate)
    {
        VectorBuffer msg;
        msg.WriteString("candidate");
        msg.WriteString(std::string(candidate));
        msg.WriteString(candidate.mid());
        SendSignal(msg);
        // URHO3D_LOGDEBUG("onLocalCandidate: type=candidate, mid={}, sdp={}", candidate.mid(), std::string(candidate));
    });

    // Server initializes data channels
    if (server != nullptr)
    {
        using namespace std::chrono_literals;
        std::shared_ptr<rtc::DataChannel> channels[4];
        channels[PacketType::UnreliableUnordered] =
            peerConnection->createDataChannel("uu", {{rtc::Reliability::Type::Rexmit, true, 0}});
        channels[PacketType::Reliable] =
            peerConnection->createDataChannel("ru", {{rtc::Reliability::Type::Reliable, true}});
        channels[PacketType::Ordered] =
            peerConnection->createDataChannel("uo", {{rtc::Reliability::Type::Rexmit, false, 0}});
        channels[PacketType::ReliableOrdered] =
            peerConnection->createDataChannel("ro", {{rtc::Reliability::Type::Reliable, false}});
        {
            MutexLock lock(channelMutex_);
            ea::copy(ea::begin(channels), ea::end(channels), ea::begin(dataChannels_));
        }
        for (int i = 0; i < URHO3D_ARRAYSIZE(dataChannels_); i++)
        {
            const auto& dc = channels[i];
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

    peerConnection->onDataChannel([this, isServer = server != nullptr](std::shared_ptr<rtc::DataChannel> dc)
    {
        PacketTypeFlags packetType = {};
        if (dc->reliability().type == rtc::Reliability::Type::Reliable)
            packetType |= PacketType::Reliable;
        if (!dc->reliability().unordered)
            packetType |= PacketType::Ordered;

        // Only the server creates the channels, one for each type. The other side cannot add more.
        bool isExpected = false;
        {
            MutexLock lock(channelMutex_);
            isExpected = !isServer && !dataChannels_[packetType];
            if (isExpected)
                dataChannels_[packetType] = dc;
        }
        if (!isExpected)
        {
            URHO3D_LOGWARNING("Unexpected data channel '{}' is closed", dc->label().c_str());
            dc->close();
            return;
        }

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
        const auto peer = GetPeer();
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
        const auto peer = GetPeer();
        if (peer && peer->state() != rtc::PeerConnection::State::Connected)
        {
            URHO3D_LOGDEBUG("Websocket is closed before the connection opened.");
            AbortConnect();
        }
    });
}

} // namespace Urho3D
