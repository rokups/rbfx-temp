// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/RenderAPI/RenderAPIUtils.h>

TEST_CASE("GetTriangleCount counts the triangles of each primitive type")
{
    CHECK(GetTriangleCount(TRIANGLE_LIST, 36) == 12);
    CHECK(GetTriangleCount(TRIANGLE_STRIP, 4) == 2);
    CHECK(GetTriangleCount(TRIANGLE_FAN, 5) == 3);
    CHECK(GetTriangleCount(TRIANGLE_STRIP, 1) == 0);
    CHECK(GetTriangleCount(LINE_LIST, 36) == 0);
    CHECK(GetTriangleCount(LINE_STRIP, 36) == 0);
    CHECK(GetTriangleCount(POINT_LIST, 36) == 0);
}
