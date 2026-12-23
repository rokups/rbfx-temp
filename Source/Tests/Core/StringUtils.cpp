// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Core/StringUtils.h>

TEST_CASE("HexStringToBuffer rejects odd number of digits")
{
    ea::vector<unsigned char> buffer;
    REQUIRE_FALSE(HexStringToBuffer(buffer, "abc"));
    REQUIRE(buffer.empty());

    REQUIRE(HexStringToBuffer(buffer, "aB01"));
    REQUIRE(buffer == ea::vector<unsigned char>{0xab, 0x01});
}
