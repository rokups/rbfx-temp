// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Core/Spline.h>

TEST_CASE("Spline samples a Bezier curve")
{
    const Spline spline{ea::vector<Variant>{0.0f, 4.0f, 0.0f, 8.0f}, BEZIER_CURVE};

    // 0.125 * 0 + 0.375 * 4 + 0.375 * 0 + 0.125 * 8
    CHECK(spline.GetPoint(0.5f).GetFloat() == 2.5f);
    CHECK(spline.GetPoint(1.0f).GetFloat() == 8.0f);
}

TEST_CASE("Spline ignores knot removal when it is empty")
{
    Spline spline;
    spline.RemoveKnot();
    CHECK(spline.GetKnots().empty());
}
