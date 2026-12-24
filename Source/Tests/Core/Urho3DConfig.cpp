// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Urho3DConfig.h>

TEST_CASE("C++ standard macros select the current standard")
{
    // The engine needs C++17 or later
    int least = 0;
    URHO_CPP11(least |= 1;)
    URHO_CPP14(least |= 2;)
    URHO_CPP17(least |= 4;)
    CHECK(least == 7);

    int exact = 0;
    URHO_CPP11_ONLY(exact |= 1;)
    URHO_CPP14_ONLY(exact |= 2;)
    URHO_CPP17_ONLY(exact |= 4;)
    CHECK(exact == (URHO_CPLUSPLUS < URHO_CPP20_STANDARD ? 4 : 0));
}
