// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once

#include "Urho3D/Core/Macros.h"
#include "Urho3D/Math/Vector3.h"

#include <cstdint>

// Highway functions are also in the optimized region, so they can be inlined in debug builds
URHO3D_BEGIN_OPTIMIZED

#include <hwy/highway.h>

// The Highway emulation is slower than plain scalar code, so targets without SIMD use the scalar code
#if HWY_TARGET == HWY_EMU128 || HWY_TARGET == HWY_SCALAR
    #define URHO3D_SIMD 0
#else
    #define URHO3D_SIMD 1
#endif

namespace Urho3D
{

/// Internal helpers for the SIMD code of the math types.
/// Vectors are passed by reference, because 32-bit MSVC cannot pass more than three of them by value.
namespace Simd
{

namespace hn = hwy::HWY_NAMESPACE;

constexpr hn::FixedTag<float, 4> Float4Tag{};
using Float4 = hn::Vec<hn::FixedTag<float, 4>>;

/// Transpose 4x4 matrix.
HWY_INLINE void Transpose(const Float4& r0, const Float4& r1, const Float4& r2, const Float4& r3,
    Float4& c0, Float4& c1, Float4& c2, Float4& c3)
{
    const auto d = Float4Tag;
    const Float4 lo01 = hn::InterleaveLower(d, r0, r1);
    const Float4 lo23 = hn::InterleaveLower(d, r2, r3);
    const Float4 hi01 = hn::InterleaveUpper(d, r0, r1);
    const Float4 hi23 = hn::InterleaveUpper(d, r2, r3);
    c0 = hn::ConcatLowerLower(d, lo23, lo01);
    c1 = hn::ConcatUpperUpper(d, lo23, lo01);
    c2 = hn::ConcatLowerLower(d, hi23, hi01);
    c3 = hn::ConcatUpperUpper(d, hi23, hi01);
}

/// Return c0 * x + c1 * y + c2 * z + c3.
HWY_INLINE Float4 MulColumns(const Float4& c0, const Float4& c1, const Float4& c2, const Float4& c3,
    const Float4& x, const Float4& y, const Float4& z)
{
    return hn::Add(hn::MulAdd(c0, x, hn::Mul(c2, z)), hn::MulAdd(c1, y, c3));
}

/// Return l.x * r0 + l.y * r1 + l.z * r2 + last.
HWY_INLINE Float4 MulRow(
    const Float4& l, const Float4& r0, const Float4& r1, const Float4& r2, const Float4& last)
{
    return hn::Add(hn::MulAdd(hn::Broadcast<0>(l), r0, hn::Mul(hn::Broadcast<1>(l), r1)),
        hn::MulAdd(hn::Broadcast<2>(l), r2, last));
}

/// Return the dot product in each lane.
HWY_INLINE Float4 DotVector(const Float4& a, const Float4& b)
{
    const Float4 n = hn::Mul(a, b);
    const Float4 s = hn::Add(n, hn::Shuffle2301(n));
    return hn::Add(s, hn::Shuffle0123(s));
}

HWY_INLINE Vector3 ToVector3(const Float4& v)
{
    return Vector3(hn::GetLane(v), hn::ExtractLane(v, 1), hn::ExtractLane(v, 2));
}

}

}

URHO3D_END_OPTIMIZED
