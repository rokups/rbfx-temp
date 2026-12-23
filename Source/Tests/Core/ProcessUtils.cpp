// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Core/ProcessUtils.h>

TEST_CASE("ParseArguments keeps quotes in split arguments")
{
    char arg0[] = "app";
    char arg1[] = "{\"a b\": 1}";
    char arg2[] = "";
    char* argv[] = {arg0, arg1, arg2};
    REQUIRE(ParseArguments(3, argv) == ea::vector<ea::string>{"{\"a b\": 1}", ""});
}
