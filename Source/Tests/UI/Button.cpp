// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/UI/Button.h>

TEST_CASE("Button is pressed only by a left button drag")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto button = MakeShared<Button>(context);

    button->OnDragMove({}, {}, {}, MOUSEB_RIGHT, QUAL_NONE, nullptr);
    CHECK_FALSE(button->IsPressed());

    button->OnDragMove({}, {}, {}, MOUSEB_LEFT, QUAL_NONE, nullptr);
    CHECK(button->IsPressed());
}
