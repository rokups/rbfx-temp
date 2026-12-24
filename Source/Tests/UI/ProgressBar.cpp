// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/UI/ProgressBar.h>
#include <Urho3D/UI/Text.h>

namespace
{

ea::string GetPercentText(ProgressBar* bar)
{
    return bar->GetChildStaticCast<Text>(ea::string("S_Text"))->GetText();
}

} // namespace

TEST_CASE("ProgressBar with range 0 shows 0 percent")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto bar = MakeShared<ProgressBar>(context);

    bar->SetRange(0.0f);

    CHECK(GetPercentText(bar) == "0 %");
}
