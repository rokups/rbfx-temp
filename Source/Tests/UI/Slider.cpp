// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/UI/Slider.h>

TEST_CASE("Slider drag without free length keeps the value")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto slider = MakeShared<Slider>(context);
    slider->SetSize(100, 20);
    slider->GetKnob()->SetFixedSize(100, 10);

    slider->OnDragBegin({5, 5}, {5, 5}, MOUSEB_LEFT, QUAL_NONE, nullptr);
    slider->OnDragMove({9, 5}, {9, 5}, {4, 0}, MOUSEB_LEFT, QUAL_NONE, nullptr);

    CHECK(slider->GetValue() == 0.0f);
}
