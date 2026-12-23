// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/ReflectionProbeData.h>

TEST_CASE("Reflection probe priority has precedence over volume")
{
    const ReflectionProbeReference low{nullptr, 0, 1.0f};
    const ReflectionProbeReference high{nullptr, 10, 0.5f};
    const ReflectionProbeReference highLarge{nullptr, 10, 0.8f};

    CHECK(high.IsMoreImportantThan(low));
    CHECK_FALSE(low.IsMoreImportantThan(high));
    CHECK(highLarge.IsMoreImportantThan(high));
    CHECK_FALSE(high.IsMoreImportantThan(highLarge));
}
