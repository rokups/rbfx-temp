// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/RenderAPI/RenderAPIUtils.h>

TEST_CASE("ParseVertexAttribute rejects an unknown name")
{
    const auto texCoord = ParseVertexAttribute("iTexCoord12");
    REQUIRE(texCoord);
    CHECK(texCoord->semantic_ == SEM_TEXCOORD);
    CHECK(texCoord->semanticIndex_ == 12);

    CHECK_FALSE(ParseVertexAttribute("iUnknown"));
}
