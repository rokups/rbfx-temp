// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Container/Str.h>
#include <Urho3D/Core/StringUtils.h>

TEST_CASE("HexStringToBuffer rejects odd number of digits")
{
    ea::vector<unsigned char> buffer;
    REQUIRE_FALSE(HexStringToBuffer(buffer, "abc"));
    REQUIRE(buffer.empty());

    REQUIRE(HexStringToBuffer(buffer, "aB01"));
    REQUIRE(buffer == ea::vector<unsigned char>{0xab, 0x01});
}

TEST_CASE("Compare handles shared storage and empty strings")
{
    const char* text = "abc";
    CHECK(Compare(text, text) == 0);
    CHECK(Compare({text, 2}, {text, 3}) < 0);
    CHECK(Compare("", "") == 0);
    CHECK(Compare("", "a") < 0);
}

TEST_CASE("UTF-8 decode stops at the end of a view")
{
    // The view cuts the two-byte character
    const ea::string_view view{"a\xc3\xa9", 2};
    CHECK(LengthUTF8(view) == 2);

    unsigned byteOffset = 1;
    CHECK(NextUTF8Char(view, byteOffset) == '?');
    CHECK(byteOffset == 2);
    CHECK(NextUTF8Char(view, byteOffset) == 0);
    CHECK(byteOffset == 2);
}
