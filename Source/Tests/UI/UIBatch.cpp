// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/UI/BorderImage.h>
#include <Urho3D/UI/UIBatch.h>

TEST_CASE("Tiled UI quad with an empty source part adds nothing")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto element = MakeShared<BorderImage>(context);
    ea::vector<float> vertexData;
    UIBatch batch(element, BLEND_ALPHA, IntRect(0, 0, 100, 100), nullptr, &vertexData);

    batch.AddQuad(0, 0, 10, 10, 0, 0, 0, 10, true);
    batch.AddQuad(0, 0, 10, 10, 0, 0, 10, 0, true);

    CHECK(vertexData.empty());
}
