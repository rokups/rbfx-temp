// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Core/Timer.h>
#include <Urho3D/Network/DataChannel/DataChannelConnection.h>
#include <Urho3D/Network/DataChannel/DataChannelServer.h>
#include <Urho3D/Network/Network.h>
#include <Urho3D/Network/NetworkMessageLogger.h>
#include <Urho3D/Network/NetworkStatisticsCounter.h>

#include <rtc/peerconnection.hpp>
#include <rtc/websocket.hpp>

#include <EASTL/functional.h>

namespace
{

/// Run frames until the condition is true. Return false on timeout.
bool WaitFor(Context* context, const ea::function<bool()>& condition)
{
    for (unsigned i = 0; i < 1000; ++i)
    {
        Tests::RunFrame(context, 1.0f / 60.0f);
        if (condition())
            return true;
        Time::Sleep(5);
    }
    return false;
}

/// Wait without frames, so that the main thread tasks stay in the queue. Return false on timeout.
bool WaitForNetwork(const ea::function<bool()>& condition)
{
    for (unsigned i = 0; i < 1000; ++i)
    {
        if (condition())
            return true;
        Time::Sleep(5);
    }
    return false;
}

class TestConnection : public DataChannelConnection
{
public:
    using DataChannelConnection::AreAllChannelsOpen;
    using DataChannelConnection::DataChannelConnection;
};

} // namespace

TEST_CASE("Network creates the default server and connection")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto network = context->GetSubsystem<Network>();

    const auto server = network->CreateServer();
    REQUIRE(server);
    CHECK(server->IsInstanceOf<DataChannelServer>());

    const auto connection = network->CreateConnection();
    REQUIRE(connection);
    CHECK(connection->IsInstanceOf<DataChannelConnection>());
}

TEST_CASE("DataChannel server removes a client that leaves before the connection opens")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto server = MakeShared<DataChannelServer>(context);
    REQUIRE(server->Listen(URL("ws://127.0.0.1:27631")));

    // A plain WebSocket never answers the WebRTC offer, so the connection stays in the Connecting state.
    auto socket = std::make_shared<rtc::WebSocket>();
    socket->open("ws://127.0.0.1:27631");
    REQUIRE(WaitFor(context, [&] { return server->GetConnections().size() == 1; }));
    REQUIRE(WaitFor(context, [&] { return socket->isOpen(); }));

    socket->close();
    CHECK(WaitFor(context, [&] { return server->GetConnections().empty(); }));

    server->Stop();
}

TEST_CASE("DataChannel connection is disconnected by the user after the client left")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto server = MakeShared<DataChannelServer>(context);
    auto serverConnection = MakeShared<TestConnection>(context);
    unsigned numConnects = 0;
    unsigned numDisconnects = 0;
    serverConnection->OnConnected.Subscribe(serverConnection.Get(), [&]
    {
        ++numConnects;
        serverConnection->Disconnect();
    });
    serverConnection->OnDisconnected.Subscribe(serverConnection.Get(), [&] { ++numDisconnects; });
    server->SetConnectionFactory([&] { return serverConnection; });
    REQUIRE(server->Listen(URL("ws://127.0.0.1:27635")));
    auto client = MakeShared<TestConnection>(context);
    REQUIRE(client->Connect(URL("ws://127.0.0.1:27635")));

    // The client connects and leaves before the main thread runs a task.
    REQUIRE(WaitForNetwork([&] { return serverConnection->AreAllChannelsOpen() && client->AreAllChannelsOpen(); }));
    client->GetPeer()->close();
    REQUIRE(WaitForNetwork([&] { return !serverConnection->GetPeer(); }));
    CHECK(numConnects == 0);

    CHECK(WaitFor(context, [&] { return serverConnection->IsDisconnected() && client->IsDisconnected(); }));
    CHECK(numConnects == 1);
    CHECK(numDisconnects == 1);
    CHECK(server->GetConnections().empty());
    server->Stop();
}

TEST_CASE("DataChannel connection becomes disconnected when the connection attempt fails")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto connection = MakeShared<DataChannelConnection>(context);
    unsigned numDisconnects = 0;
    unsigned numExpectedDisconnects = 1;
    connection->OnDisconnected.Subscribe(connection.Get(), [&]
    {
        if (++numDisconnects < numExpectedDisconnects)
            CHECK(connection->Connect(URL("ws://127.0.0.1:27632")));
    });

    SECTION("Server is offline")
    {
        REQUIRE(connection->Connect(URL("ws://127.0.0.1:27632")));
    }

    SECTION("User disconnects while connecting")
    {
        REQUIRE(connection->Connect(URL("ws://127.0.0.1:27632")));
        connection->Disconnect();
    }

    SECTION("Handler of the disconnection connects again")
    {
        numExpectedDisconnects = 3;
        REQUIRE(connection->Connect(URL("ws://127.0.0.1:27632")));
        connection->Disconnect();
    }

    CHECK(WaitFor(context, [&] { return connection->IsDisconnected(); }));
    CHECK(numDisconnects == numExpectedDisconnects);

    // The next attempt must be possible.
    CHECK(connection->Connect(URL("ws://127.0.0.1:27632")));
    connection->Disconnect();
    CHECK(WaitFor(context, [&] { return connection->IsDisconnected(); }));
}

TEST_CASE("DataChannel server closes an extra data channel from a client")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto server = MakeShared<DataChannelServer>(context);
    REQUIRE(server->Listen(URL("ws://127.0.0.1:27633")));
    auto client = MakeShared<DataChannelConnection>(context);
    REQUIRE(client->Connect(URL("ws://127.0.0.1:27633")));
    REQUIRE(WaitFor(context, [&] { return client->IsConnected(); }));
    REQUIRE(WaitFor(context, [&] { return server->GetConnections().size() == 1; }));
    REQUIRE(WaitFor(context, [&] { return server->GetConnections()[0]->IsConnected(); }));

    const auto extraChannel = client->GetPeer()->createDataChannel("extra");
    CHECK(WaitFor(context, [&] { return extraChannel->isClosed(); }));
    CHECK(server->GetConnections().size() == 1);
    CHECK(client->IsConnected());

    client->Disconnect();
    CHECK(WaitFor(context, [&] { return server->GetConnections().empty(); }));
    server->Stop();
}

// On Windows, SO_REUSEADDR permits a second bind to the same port.
#ifndef _WIN32
TEST_CASE("DataChannel server fails to listen on a used port")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto server = MakeShared<DataChannelServer>(context);
    REQUIRE(server->Listen(URL("ws://127.0.0.1:27634")));

    auto other = MakeShared<DataChannelServer>(context);
    CHECK_FALSE(other->Listen(URL("ws://127.0.0.1:27634")));
    CHECK_FALSE(other->IsListening());

    server->Stop();
}

#endif

TEST_CASE("Network statistics and logger unsubscribe when they are destroyed")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto connection = MakeShared<DataChannelConnection>(context);
    {
        NetworkStatisticsCounter counter(connection);
        NetworkMessageLogger logger(connection);
    }

    const unsigned char data[4]{};
    connection->NetworkConnection::SendData(data);
    connection->NetworkConnection::SendMessage(MSG_USER, data);
    CHECK_FALSE(connection->OnSendData.HasSubscriptions());
    CHECK_FALSE(connection->OnSendMessage.HasSubscriptions());
}
