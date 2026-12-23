// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Core/Timer.h>
#include <Urho3D/Network/DataChannel/DataChannelConnection.h>
#include <Urho3D/Network/DataChannel/DataChannelServer.h>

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

} // namespace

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
