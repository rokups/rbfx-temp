// Copyright (c) 2025-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Math/MathDefs.h>

TEST_CASE("Zigzag integer encoding and decoding")
{
    static_assert(ZigzagEncode(0) == 0);
    static_assert(ZigzagEncode(-1) == 1);
    static_assert(ZigzagEncode(1) == 2);
    static_assert(ZigzagEncode(-2) == 3);
    static_assert(ZigzagEncode(2) == 4);

    static_assert(0 == ZigzagDecode(0));
    static_assert(-1 == ZigzagDecode(1));
    static_assert(1 == ZigzagDecode(2));
    static_assert(-2 == ZigzagDecode(3));
    static_assert(2 == ZigzagDecode(4));

    static_assert(ZigzagEncode(static_cast<std::int8_t>(-2)) == static_cast<std::uint8_t>(3));
    static_assert(ZigzagEncode(static_cast<std::int8_t>(2)) == static_cast<std::uint8_t>(4));
    static_assert(static_cast<std::int8_t>(-2) == ZigzagDecode(static_cast<std::uint8_t>(3)));
    static_assert(static_cast<std::int8_t>(2) == ZigzagDecode(static_cast<std::uint8_t>(4)));

    static_assert(INT_MIN == ZigzagDecode(ZigzagEncode(INT_MIN)));
    static_assert(INT_MAX == ZigzagDecode(ZigzagEncode(INT_MAX)));
}

TEST_CASE("Wrap fits a value in the half-open range")
{
    CHECK(Wrap(370.0f, -180.0f, 180.0f) == 10.0f);
    CHECK(Wrap(180.0f, -180.0f, 180.0f) == -180.0f);
    CHECK(Wrap(-190.0f, -180.0f, 180.0f) == 170.0f);
    CHECK(Wrap(12, 2, 5) == 3);
    CHECK(Wrap(5, 2, 5) == 2);
    CHECK(Wrap(-1, 2, 5) == 2);
    CHECK(Wrap(7, 3, 3) == 3);
    CHECK(Wrap(7.0f, 3.0f, 3.0f) == 3.0f);
    CHECK(Wrap(-1e-9f, 0.0f, 360.0f) == 0.0f);
    CHECK(Wrap(1u, 2u, 5u) == 4u);
    CHECK(Wrap<short>(-1, 2, 5) == 2);
    CHECK(Wrap<unsigned char>(7, 2, 5) == 4);
}

TEST_CASE("Average of signed integers keeps the sign")
{
    const int negative[] = {-2, -4};
    CHECK(Average(ea::begin(negative), ea::end(negative)) == -3);
    CHECK(Average(ea::begin(negative), ea::begin(negative)) == 0);
    const float floats[] = {1.0f, 2.0f};
    CHECK(Average(ea::begin(floats), ea::end(floats)) == 1.5f);
}
