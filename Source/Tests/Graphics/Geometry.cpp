// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Geometry.h>
#include <Urho3D/Graphics/IndexBuffer.h>

TEST_CASE("Geometry depends on the current index buffer")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto geometry = MakeShared<Geometry>(context);
    auto buffer = MakeShared<IndexBuffer>(context);
    buffer->SetSize(3, false);

    geometry->SetIndexBuffer(buffer);
    const unsigned oldHash = geometry->GetPipelineStateHash();
    buffer->SetSize(3, true);
    CHECK(geometry->GetPipelineStateHash() != oldHash);
}
