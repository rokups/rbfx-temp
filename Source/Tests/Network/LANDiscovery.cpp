// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Core/CoreEvents.h>
#include <Urho3D/IO/VectorBuffer.h>
#include <Urho3D/Network/LANDiscoveryManager.h>
#include <Urho3D/Network/NetworkEvents.h>
#include <Urho3D/Scene/Node.h>

// The test sends raw datagrams with POSIX sockets.
#ifndef _WIN32

#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

TEST_CASE("LANDiscoveryManager closes its sockets")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto nextDescriptor = []
    {
        const int descriptor = dup(0);
        close(descriptor);
        return descriptor;
    };
    const int before = nextDescriptor();

    auto discovery = MakeShared<LANDiscoveryManager>(context);
    REQUIRE(discovery->Start(27641, LANDiscoveryMode::Local));
    REQUIRE(discovery->Start(27641, LANDiscoveryMode::Local));
    discovery = nullptr;
    CHECK(nextDescriptor() == before);
}

TEST_CASE("LANDiscoveryManager reports each host")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const unsigned short port = 27640;

    auto discovery = MakeShared<LANDiscoveryManager>(context);
    discovery->SetBroadcastTimeMs(0);
    REQUIRE(discovery->Start(port, LANDiscoveryMode::Local));

    ea::vector<ea::string> hosts;
    auto listener = MakeShared<Node>(context);
    listener->SubscribeToEvent(E_NETWORKHOSTDISCOVERED, [&](VariantMap& args)
    {
        hosts.push_back(args[NetworkHostDiscovered::P_BEACON].GetVariantMap().at("name").GetString());
    });

    VectorBuffer beacon;
    beacon.WriteStringHash("rbfx-LANDiscovery-v1");
    beacon.WriteVariantMap(VariantMap{{"name", "host"}});

    const int sender = socket(AF_INET, SOCK_DGRAM, 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(port);
    for (unsigned i = 0; i < 3; ++i)
    {
        REQUIRE(sendto(sender, beacon.GetData(), beacon.GetSize(), 0, reinterpret_cast<sockaddr*>(&address),
            sizeof(address)) == static_cast<ssize_t>(beacon.GetSize()));
    }

    discovery->SendEvent(E_UPDATE);
    CHECK(hosts == ea::vector<ea::string>{"host", "host", "host"});

    const auto sendTwice = [&]
    {
        for (unsigned i = 0; i < 2; ++i)
        {
            sendto(sender, beacon.GetData(), beacon.GetSize(), 0, reinterpret_cast<sockaddr*>(&address),
                sizeof(address));
        }
    };

    // A handler can start the manager again. The new socket has no queued packets.
    unsigned numCalls = 0;
    listener->SubscribeToEvent(E_NETWORKHOSTDISCOVERED, [&]
    {
        ++numCalls;
        CHECK(discovery->Start(port, LANDiscoveryMode::Local));
    });
    sendTwice();
    discovery->SendEvent(E_UPDATE);
    CHECK(numCalls == 1);

    // A handler can stop and release the manager while it reads the queued packets.
    numCalls = 0;
    listener->SubscribeToEvent(E_NETWORKHOSTDISCOVERED, [&]
    {
        ++numCalls;
        discovery->Stop();
        discovery = nullptr;
    });
    sendTwice();
    discovery->SendEvent(E_UPDATE);
    CHECK(numCalls == 1);

    close(sender);
}

#endif
