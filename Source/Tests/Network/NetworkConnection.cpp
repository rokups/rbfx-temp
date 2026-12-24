// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"
#include "../NetworkUtils.h"

namespace
{

using ConnectionPtr = SharedPtr<Tests::InMemoryConnection>;

SharedPtr<Tests::TestNetworkServer> CreateServer(Context* context)
{
    auto server = MakeShared<Tests::TestNetworkServer>(context);
    server->SetConnectionFactory([server = server.Get()]
    {
        auto connection = MakeShared<Tests::InMemoryConnection>(server->GetContext());
        connection->SetServerSide(server);
        return connection;
    });
    REQUIRE(server->Listen(URL("memory://server")));
    return server;
}

/// Return the client side and the server side of a new connection.
ea::pair<ConnectionPtr, ConnectionPtr> CreateConnectionPair(Tests::TestNetworkServer* server)
{
    const auto client = MakeShared<Tests::InMemoryConnection>(server->GetContext());
    const auto serverSide = StaticCast<Tests::InMemoryConnection>(server->CreateConnection());
    client->SetPeer(serverSide);
    serverSide->SetPeer(client);
    return {client, serverSide};
}

} // namespace

TEST_CASE("Network connection connects, transfers messages and disconnects")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto server = CreateServer(context);
    const auto [client, serverSide] = CreateConnectionPair(server);

    ea::vector<ea::string> events;
    const auto addEvent = [&](const char* name) { return [&events, name](auto&&...) { events.push_back(name); }; };
    client->OnConnected.Subscribe(client.Get(), addEvent("client connected"));
    client->OnDisconnected.Subscribe(client.Get(), addEvent("client disconnected"));
    server->OnConnected.Subscribe(server.Get(), addEvent("server connected"));
    server->OnDisconnected.Subscribe(server.Get(), addEvent("server disconnected"));

    ea::vector<ea::pair<NetworkMessageId, ByteVector>> messages;
    const auto receive = [&](NetworkMessageId messageId, ConstByteSpan payload, bool& isHandled)
    {
        messages.emplace_back(messageId, ByteVector(payload.begin(), payload.end()));
        isHandled = true;
    };
    serverSide->OnMessageReceived.Subscribe(serverSide.Get(), receive);
    client->OnMessageReceived.Subscribe(client.Get(), receive);

    const ByteVector payload{1, 2, 3};
    const auto messageId = static_cast<NetworkMessageId>(MSG_USER + 300);
    CHECK_FALSE(client->SendMessage(messageId, payload));

    serverSide->DispatchConnected();
    client->DispatchConnected();
    CHECK(client->IsConnected());
    CHECK(events == ea::vector<ea::string>{"server connected", "client connected"});
    REQUIRE(server->GetConnections().size() == 1);
    CHECK(server->GetConnections()[0] == serverSide);

    CHECK(client->SendMessage(messageId, payload));
    CHECK(client->SendMessage(MSG_USER, {}));
    CHECK(messages.empty());
    CHECK(client->FlushOutgoing() == 2);
    REQUIRE(messages.size() == 2);
    CHECK(messages[0].first == messageId);
    CHECK(messages[0].second == payload);
    CHECK(messages[1].first == MSG_USER);
    CHECK(messages[1].second.empty());

    CHECK(serverSide->SendMessage(messageId, payload));
    CHECK(serverSide->FlushOutgoing() == 1);
    REQUIRE(messages.size() == 3);
    CHECK(messages[2].second == payload);

    events.clear();
    client->Disconnect();
    CHECK(client->IsDisconnected());
    CHECK(serverSide->IsDisconnected());
    CHECK(events == ea::vector<ea::string>{"client disconnected", "server disconnected"});
    CHECK(server->GetConnections().empty());
    CHECK_FALSE(client->SendMessage(messageId, payload));
}

TEST_CASE("ManualConnection is a NetworkConnection")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    CHECK(MakeShared<Tests::ManualConnection>(context, 0)->IsInstanceOf<NetworkConnection>());
}

TEST_CASE("Network server disconnects all clients on stop")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto server = CreateServer(context);

    ea::vector<ConnectionPtr> clients;
    for (unsigned i = 0; i < 3; ++i)
    {
        const auto [client, serverSide] = CreateConnectionPair(server);
        serverSide->DispatchConnected();
        client->DispatchConnected();
        clients.push_back(client);
    }
    CHECK(server->GetConnections().size() == 3);

    server->Stop();
    CHECK_FALSE(server->IsListening());
    CHECK(server->GetConnections().empty());
    for (const auto& client : clients)
        CHECK(client->IsDisconnected());

    // The Network subsystem releases the server after the last disconnection
    const WeakPtr<Tests::TestNetworkServer> weakServer{server};
    server = nullptr;
    CHECK(weakServer.Expired());
}
