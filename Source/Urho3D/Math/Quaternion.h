// Copyright (c) 2008-2022 the Urho3D project.
// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once

#include "Urho3D/Core/Macros.h"
#include "Urho3D/Math/Matrix3.h"

#include "Urho3D/Math/Simd.h"

#include <cfloat>
#include <cstring>

URHO3D_BEGIN_OPTIMIZED

namespace Urho3D
{

/// Rotation represented as a four-dimensional normalized vector.
class URHO3D_API Quaternion
{
public:
    /// Construct an identity quaternion.
    Quaternion() noexcept
       :w_(1.0f),
        x_(0.0f),
        y_(0.0f),
        z_(0.0f)
    {
    }

    /// Copy-construct from another quaternion.
    Quaternion(const Quaternion& quat) noexcept = default;

    /// Construct from values.
    Quaternion(float w, float x, float y, float z) noexcept
       :w_(w),
        x_(x),
        y_(y),
        z_(z)
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        hn::StoreU(hn::Dup128VecFromValues(d, w, x, y, z), d, &w_);
#endif
    }

    /// Construct from a float array.
    explicit Quaternion(const float data[]) noexcept
       :w_(data[0]),
        x_(data[1]),
        y_(data[2]),
        z_(data[3])
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        hn::StoreU(hn::LoadU(d, data), d, &w_);
#endif
    }

    /// Construct from an angle (in degrees) and axis.
    Quaternion(float angle, const Vector3& axis) noexcept
    {
        FromAngleAxis(angle, axis);
    }

    /// Construct from an angle (in degrees, for Urho2D).
    explicit Quaternion(float angle) noexcept
    {
        FromAngleAxis(angle, Vector3::FORWARD);
    }

    /// Construct from Euler angles (in degrees). Equivalent to Y*X*Z.
    Quaternion(float x, float y, float z) noexcept
    {
        FromEulerAngles(x, y, z);
    }

    /// Construct from Euler angles (in degrees).
    explicit Quaternion(const Vector3& angles) noexcept
    {
        FromEulerAngles(angles.x_, angles.y_, angles.z_);
    }

    /// Construct from the rotation difference between two direction vectors.
    Quaternion(const Vector3& start, const Vector3& end) noexcept
    {
        FromRotationTo(start, end);
    }

    /// Construct from orthonormal axes.
    Quaternion(const Vector3& xAxis, const Vector3& yAxis, const Vector3& zAxis) noexcept
    {
        FromAxes(xAxis, yAxis, zAxis);
    }

    /// Construct from a rotation matrix.
    explicit Quaternion(const Matrix3& matrix) noexcept
    {
        FromRotationMatrix(matrix);
    }

    /// Construct from angular velocity assuming unit time.
    /// Note: Absolute value of angular velocity is measured in radians.
    static Quaternion FromAngularVelocity(const Vector3& angularVelocity);

    /// Assign from another quaternion.
    URHO3D_OPTIMIZED_INLINE Quaternion& operator =(const Quaternion& rhs) noexcept
    {
        // MSVC compiles default assignment to slow string instructions in debug builds
#if URHO3D_SIMD
        memcpy(static_cast<void*>(this), &rhs, sizeof(*this));
#else
        w_ = rhs.w_;
        x_ = rhs.x_;
        y_ = rhs.y_;
        z_ = rhs.z_;
#endif
        return *this;
    }

    /// Add-assign a quaternion.
    URHO3D_OPTIMIZED_INLINE Quaternion& operator +=(const Quaternion& rhs)
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        hn::StoreU(hn::Add(hn::LoadU(d, &w_), hn::LoadU(d, &rhs.w_)), d, &w_);
        return *this;
#else
        w_ += rhs.w_;
        x_ += rhs.x_;
        y_ += rhs.y_;
        z_ += rhs.z_;
        return *this;
#endif
    }

    /// Multiply-assign a scalar.
    URHO3D_OPTIMIZED_INLINE Quaternion& operator *=(float rhs)
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        hn::StoreU(hn::Mul(hn::LoadU(d, &w_), hn::Set(d, rhs)), d, &w_);
        return *this;
#else
        w_ *= rhs;
        x_ *= rhs;
        y_ *= rhs;
        z_ *= rhs;
        return *this;
#endif
    }

    /// Test for equality with another quaternion without epsilon.
    URHO3D_OPTIMIZED_INLINE bool operator ==(const Quaternion& rhs) const
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        return hn::AllTrue(d, hn::Eq(hn::LoadU(d, &w_), hn::LoadU(d, &rhs.w_)));
#else
        return w_ == rhs.w_ && x_ == rhs.x_ && y_ == rhs.y_ && z_ == rhs.z_;
#endif
    }

    /// Test for inequality with another quaternion without epsilon.
    bool operator !=(const Quaternion& rhs) const { return !(*this == rhs); }

    /// Multiply with a scalar.
    URHO3D_OPTIMIZED_INLINE Quaternion operator *(float rhs) const
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        Quaternion ret;
        hn::StoreU(hn::Mul(hn::LoadU(d, &w_), hn::Set(d, rhs)), d, &ret.w_);
        return ret;
#else
        return Quaternion(w_ * rhs, x_ * rhs, y_ * rhs, z_ * rhs);
#endif
    }

    /// Return negation.
    URHO3D_OPTIMIZED_INLINE Quaternion operator -() const
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        Quaternion ret;
        hn::StoreU(hn::Neg(hn::LoadU(d, &w_)), d, &ret.w_);
        return ret;
#else
        return Quaternion(-w_, -x_, -y_, -z_);
#endif
    }

    /// Add a quaternion.
    URHO3D_OPTIMIZED_INLINE Quaternion operator +(const Quaternion& rhs) const
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        Quaternion ret;
        hn::StoreU(hn::Add(hn::LoadU(d, &w_), hn::LoadU(d, &rhs.w_)), d, &ret.w_);
        return ret;
#else
        return Quaternion(w_ + rhs.w_, x_ + rhs.x_, y_ + rhs.y_, z_ + rhs.z_);
#endif
    }

    /// Subtract a quaternion.
    URHO3D_OPTIMIZED_INLINE Quaternion operator -(const Quaternion& rhs) const
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        Quaternion ret;
        hn::StoreU(hn::Sub(hn::LoadU(d, &w_), hn::LoadU(d, &rhs.w_)), d, &ret.w_);
        return ret;
#else
        return Quaternion(w_ - rhs.w_, x_ - rhs.x_, y_ - rhs.y_, z_ - rhs.z_);
#endif
    }

    /// Multiply a quaternion.
    URHO3D_OPTIMIZED_INLINE Quaternion operator *(const Quaternion& rhs) const
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        const Float4 q1 = hn::LoadU(d, &w_);
        const Float4 q2 = hn::LoadU(d, &rhs.w_);
        const Float4 x = hn::Xor(hn::Shuffle2301(q2), hn::Dup128VecFromValues(d, -0.0f, 0.0f, -0.0f, 0.0f));
        const Float4 y = hn::Xor(hn::Shuffle1032(q2), hn::Dup128VecFromValues(d, -0.0f, 0.0f, 0.0f, -0.0f));
        const Float4 z = hn::Xor(hn::Shuffle0123(q2), hn::Dup128VecFromValues(d, -0.0f, -0.0f, 0.0f, 0.0f));

        Quaternion ret;
        hn::StoreU(MulRow(q1, q2, x, y, hn::Mul(hn::Broadcast<3>(q1), z)), d, &ret.w_);
        return ret;
#else
        return Quaternion(
            w_ * rhs.w_ - x_ * rhs.x_ - y_ * rhs.y_ - z_ * rhs.z_,
            w_ * rhs.x_ + x_ * rhs.w_ + y_ * rhs.z_ - z_ * rhs.y_,
            w_ * rhs.y_ + y_ * rhs.w_ + z_ * rhs.x_ - x_ * rhs.z_,
            w_ * rhs.z_ + z_ * rhs.w_ + x_ * rhs.y_ - y_ * rhs.x_
        );
#endif
    }

    /// Multiply a Vector3.
    URHO3D_OPTIMIZED_INLINE Vector3 operator *(const Vector3& rhs) const
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        const Float4 q = hn::Shuffle0321(hn::LoadU(d, &w_));
        const Float4 v = hn::Dup128VecFromValues(d, rhs.x_, rhs.y_, rhs.z_, 0.0f);
        const Float4 w = hn::Broadcast<3>(q);
        const Float4 a_yzx = hn::Per4LaneBlockShuffle<3, 0, 2, 1>(q);
        const Float4 x = hn::Mul(q, hn::Per4LaneBlockShuffle<3, 0, 2, 1>(v));
        const Float4 qxv = hn::Sub(x, hn::Mul(a_yzx, v));
        const Float4 wv = hn::Mul(w, v);
        Float4 s = hn::Add(qxv, hn::Per4LaneBlockShuffle<3, 1, 0, 2>(wv));
        const Float4 qs = hn::Mul(q, s);
        const Float4 y = hn::Per4LaneBlockShuffle<3, 1, 0, 2>(qs);
        s = hn::Sub(hn::Mul(a_yzx, s), y);
        s = hn::Add(s, s);
        s = hn::Add(s, v);

        return ToVector3(s);
#else
        Vector3 qVec(x_, y_, z_);
        Vector3 cross1(qVec.CrossProduct(rhs));
        Vector3 cross2(qVec.CrossProduct(cross1));

        return rhs + 2.0f * (cross1 * w_ + cross2);
#endif
    }

    /// Define from an angle (in degrees) and axis.
    void FromAngleAxis(float angle, const Vector3& axis);
    /// Define from Euler angles (in degrees). Equivalent to Y*X*Z.
    void FromEulerAngles(float x, float y, float z);
    /// Define from the rotation difference between two direction vectors.
    void FromRotationTo(const Vector3& start, const Vector3& end);
    /// Define from orthonormal axes.
    void FromAxes(const Vector3& xAxis, const Vector3& yAxis, const Vector3& zAxis);
    /// Define from a rotation matrix.
    void FromRotationMatrix(const Matrix3& matrix);
    /// Define from a direction to look in and an up direction. Return true if successful, or false if would result in a NaN, in which case the current value remains.
    bool FromLookRotation(const Vector3& direction, const Vector3& up = Vector3::UP);

    /// Normalize to unit length.
    void Normalize()
    {
        *this = Normalized();
    }

    /// Return normalized to unit length. Zero quaternion is returned as is.
    URHO3D_OPTIMIZED_INLINE Quaternion Normalized() const
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        const Float4 q = hn::LoadU(d, &w_);
        // The lower limit prevents division by zero
        const Float4 lenSquared = hn::Max(DotVector(q, q), hn::Set(d, FLT_MIN));
#if HWY_ARCH_X86
        // Estimate and one Newton-Raphson step. It is faster than Sqrt and Div, but the estimate is too coarse on ARM.
        const Float4 e = hn::ApproximateReciprocalSqrt(lenSquared);
        const Float4 halfLen = hn::Mul(hn::Mul(lenSquared, hn::Set(d, 0.5f)), e);
        const Float4 ret4 = hn::Mul(q, hn::Mul(e, hn::NegMulAdd(halfLen, e, hn::Set(d, 1.5f))));
#else
        const Float4 ret4 = hn::Div(q, hn::Sqrt(lenSquared));
#endif
        // With a default constructed result, MSVC splits the vector into separate floats
        Quaternion ret = *this;
        hn::StoreU(ret4, d, &ret.w_);
        return ret;
#else
        float lenSquared = LengthSquared();
        if (!Urho3D::Equals(lenSquared, 1.0f) && lenSquared > 0.0f)
        {
            float invLen = 1.0f / sqrtf(lenSquared);
            return *this * invLen;
        }
        else
            return *this;
#endif
    }

    /// Return inverse. Identity is returned for zero quaternion.
    URHO3D_OPTIMIZED_INLINE Quaternion Inverse() const
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        const Float4 q = hn::LoadU(d, &w_);
        const Float4 lenSquared = DotVector(q, q);
        if (HWY_UNLIKELY(hn::GetLane(lenSquared) < M_EPSILON))
            return IDENTITY;
        const Float4 conjugate = hn::Xor(q, hn::Dup128VecFromValues(d, 0.0f, -0.0f, -0.0f, -0.0f));
        Quaternion ret;
        hn::StoreU(hn::Div(conjugate, lenSquared), d, &ret.w_);
        return ret;
#else
        float lenSquared = LengthSquared();
        if (lenSquared == 1.0f)
            return Conjugate();
        else if (lenSquared >= M_EPSILON)
            return Conjugate() * (1.0f / lenSquared);
        else
            return IDENTITY;
#endif
    }

    /// Return squared length.
    float LengthSquared() const
    {
        return DotProduct(*this);
    }

    /// Calculate dot product.
    URHO3D_OPTIMIZED_INLINE float DotProduct(const Quaternion& rhs) const
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        return hn::GetLane(DotVector(hn::LoadU(d, &w_), hn::LoadU(d, &rhs.w_)));
#else
        return w_ * rhs.w_ + x_ * rhs.x_ + y_ * rhs.y_ + z_ * rhs.z_;
#endif
    }

    /// Test for equality with another quaternion with epsilon.
    bool Equals(const Quaternion& rhs, float eps = M_EPSILON) const
    {
        return Urho3D::Equals(w_, rhs.w_, eps) && Urho3D::Equals(x_, rhs.x_, eps) && Urho3D::Equals(y_, rhs.y_, eps) && Urho3D::Equals(z_, rhs.z_, eps);
    }

    /// Test for equivalence with another quaternion with epsilon.
    bool Equivalent(const Quaternion& rhs, float eps = M_EPSILON) const
    {
        return Urho3D::Equals(Abs(DotProduct(rhs)), 1.0f, eps);
    }

    /// Return whether any element is NaN.
    bool IsNaN() const { return Urho3D::IsNaN(w_) || Urho3D::IsNaN(x_) || Urho3D::IsNaN(y_) || Urho3D::IsNaN(z_); }

    /// Return whether any element is Inf.
    bool IsInf() const { return Urho3D::IsInf(w_) || Urho3D::IsInf(x_) || Urho3D::IsInf(y_) || Urho3D::IsInf(z_); }

    /// Return conjugate.
    URHO3D_OPTIMIZED_INLINE Quaternion Conjugate() const
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        Quaternion ret;
        hn::StoreU(hn::Xor(hn::LoadU(d, &w_), hn::Dup128VecFromValues(d, 0.0f, -0.0f, -0.0f, -0.0f)), d, &ret.w_);
        return ret;
#else
        return Quaternion(w_, -x_, -y_, -z_);
#endif
    }

    /// Return Euler angles in degrees.
    /// @property
    Vector3 EulerAngles() const;
    /// Return yaw angle in degrees.
    /// @property{get_yaw}
    float YawAngle() const;
    /// Return pitch angle in degrees.
    /// @property{get_pitch}
    float PitchAngle() const;
    /// Return roll angle in degrees.
    /// @property{get_roll}
    float RollAngle() const;
    /// Return rotation axis.
    /// @property
    Vector3 Axis() const;
    /// Return rotation angle.
    /// @property
    float Angle() const;
    /// Return angular velocity assuming unit time.
    /// Note: Absolute value of angular velocity is measured in radians.
    Vector3 AngularVelocity() const;
    /// Return the rotation matrix that corresponds to this quaternion.
    /// @property
    Matrix3 RotationMatrix() const;
    /// Spherical interpolation with another quaternion.
    Quaternion Slerp(const Quaternion& rhs, float t) const;
    /// Normalized linear interpolation with another quaternion.
    Quaternion Nlerp(const Quaternion& rhs, float t, bool shortestPath = false) const;
    /// Decompose quaternion to swing and twist components. swing * twist is the original quaternion.
    ea::pair<Quaternion, Quaternion> ToSwingTwist(const Vector3& twistAxis) const;
    /// Return twist angle around given axis. Quaternion may or may not have additional rotation that will be ignored.
    float TwistAngle(const Vector3& axis) const;

    /// Return float data.
    const float* Data() const { return &w_; }

    /// Return as string.
    ea::string ToString() const;

    /// Return hash value for HashSet & HashMap.
    unsigned ToHash() const
    {
        unsigned hash = 37;
        hash = 37 * hash + FloatToRawIntBits(x_);
        hash = 37 * hash + FloatToRawIntBits(y_);
        hash = 37 * hash + FloatToRawIntBits(z_);
        hash = 37 * hash + FloatToRawIntBits(w_);

        return hash;
    }

    /// W coordinate.
    float w_;
    /// X coordinate.
    float x_;
    /// Y coordinate.
    float y_;
    /// Z coordinate.
    float z_;

    /// Identity quaternion.
    static const Quaternion IDENTITY;
    /// Zero quaternion.
    static const Quaternion ZERO;
};

}

URHO3D_END_OPTIMIZED
