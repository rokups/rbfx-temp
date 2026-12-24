// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/UI/Button.h>
#include <Urho3D/UI/UIEvents.h>

TEST_CASE("Button is pressed only by a left button drag")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto button = MakeShared<Button>(context);

    button->OnDragMove({}, {}, {}, MOUSEB_RIGHT, QUAL_NONE, nullptr);
    CHECK_FALSE(button->IsPressed());

    button->OnDragMove({}, {}, {}, MOUSEB_LEFT, QUAL_NONE, nullptr);
    CHECK(button->IsPressed());
}

TEST_CASE("Button does not repeat in a burst after a long frame")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto button = MakeShared<Button>(context);
    button->SetRepeat(0.5f, 10.0f);
    button->OnClickBegin({}, {}, MOUSEB_LEFT, MOUSEB_LEFT, QUAL_NONE, nullptr);
    unsigned numEvents = 0;
    button->SubscribeToEvent(button, E_PRESSED, [&] { ++numEvents; });

    button->Update(5.0f);
    button->Update(0.01f);
    button->Update(0.01f);

    // One for the long frame and one for the frame after it, then the normal rate
    CHECK(numEvents == 2);
}
