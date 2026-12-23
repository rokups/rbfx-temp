// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/IO/IOEvents.h>
#include <Urho3D/IO/Log.h>
#include <Urho3D/Scene/Node.h>

TEST_CASE("Log message handler can write to the log")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto receiver = MakeShared<Node>(context);

    ea::vector<ea::string> messages;
    receiver->SubscribeToEvent(E_LOGMESSAGE, [&](VariantMap& eventData)
    {
        messages.push_back(eventData[LogMessage::P_MESSAGE].GetString());
        URHO3D_LOGWARNING("Message from the handler");
    });
    URHO3D_LOGWARNING("First message");
    URHO3D_LOGWARNING("Second message");

    CHECK(messages == ea::vector<ea::string>{"First message", "Second message"});
}
