// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Core/Timer.h>
#include <Urho3D/Network/HttpRequest.h>

// The test server uses POSIX sockets.
#ifndef _WIN32

#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <thread>

TEST_CASE("HttpRequest sends the query and reads the response in parts")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const int listener = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t addressSize = sizeof(address);
    REQUIRE(bind(listener, reinterpret_cast<sockaddr*>(&address), addressSize) == 0);
    REQUIRE(listen(listener, 1) == 0);
    REQUIRE(getsockname(listener, reinterpret_cast<sockaddr*>(&address), &addressSize) == 0);

    ea::string request;
    std::thread server([&]
    {
        const int client = accept(listener, nullptr, nullptr);
        char buffer[1024];
        const auto size = recv(client, buffer, sizeof(buffer), 0);
        request.assign(buffer, size > 0 ? static_cast<unsigned>(size) : 0);
        const ea::string response = "HTTP/1.0 200 OK\r\n\r\nabcdef";
        send(client, response.data(), response.size(), 0);
        close(client);
    });

    auto httpRequest = MakeShared<HttpRequest>(Format("http://127.0.0.1:{}/find?name=x", ntohs(address.sin_port)));
    for (unsigned i = 0; i < 1000 && httpRequest->GetState() < HTTP_CLOSED; ++i)
        Time::Sleep(5);
    server.join();
    close(listener);

    CHECK(request.starts_with("GET /find?name=x HTTP/1.0\r\n"));
    REQUIRE(httpRequest->GetState() == HTTP_CLOSED);

    char data[8]{};
    CHECK(httpRequest->Read(data, 4) == 4);
    CHECK(httpRequest->Read(data + 4, 4) == 2);
    CHECK(ea::string(data) == "abcdef");
}

TEST_CASE("HttpRequest is destroyed while the server is silent")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const int listener = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t addressSize = sizeof(address);
    REQUIRE(bind(listener, reinterpret_cast<sockaddr*>(&address), addressSize) == 0);
    REQUIRE(listen(listener, 1) == 0);
    REQUIRE(getsockname(listener, reinterpret_cast<sockaddr*>(&address), &addressSize) == 0);

    std::thread server([&]
    {
        const int client = accept(listener, nullptr, nullptr);
        const ea::string response = "HTTP/1.0 200 OK\r\n\r\nabc";
        send(client, response.data(), response.size(), 0);
        // Keep the connection open until the client closes it.
        char buffer[1024];
        while (recv(client, buffer, sizeof(buffer), 0) > 0)
            ;
        close(client);
    });

    auto httpRequest = MakeShared<HttpRequest>(Format("http://127.0.0.1:{}/", ntohs(address.sin_port)));
    for (unsigned i = 0; i < 1000 && httpRequest->GetState() != HTTP_OPEN; ++i)
        Time::Sleep(5);
    CHECK(httpRequest->GetState() == HTTP_OPEN);

    httpRequest = nullptr;
    server.join();
    close(listener);
}

#endif
