// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Technique.h>

TEST_CASE("Technique rejects a pass with an empty name")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto technique = MakeShared<Technique>(context);

    CHECK(technique->CreatePass("") == nullptr);
    CHECK(technique->GetNumPasses() == 0);
}
