// Copyright (c) 2008-2022 the Urho3D project.
// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once

#include "Urho3D/Core/Macros.h"
#include "Urho3D/Math/Matrix4.h"

#include "Urho3D/Math/Simd.h"

URHO3D_BEGIN_OPTIMIZED

namespace Urho3D
{

/// 3x4 matrix for scene node transform calculations.
class URHO3D_API Matrix3x4
{
public:
    /// Construct an identity matrix.
    Matrix3x4() noexcept
       :m00_(1.0f),
        m01_(0.0f),
        m02_(0.0f),
        m03_(0.0f),
        m10_(0.0f),
        m11_(1.0f),
        m12_(0.0f),
        m13_(0.0f),
        m20_(0.0f),
        m21_(0.0f),
        m22_(1.0f),
        m23_(0.0f)
    {
    }

    /// Copy-construct from another matrix.
    Matrix3x4(const Matrix3x4& matrix) noexcept = default;

    /// Copy-construct from a 3x3 matrix and set the extra elements to identity.
    explicit Matrix3x4(const Matrix3& matrix) noexcept :
        m00_(matrix.m00_),
        m01_(matrix.m01_),
        m02_(matrix.m02_),
        m03_(0.0f),
        m10_(matrix.m10_),
        m11_(matrix.m11_),
        m12_(matrix.m12_),
        m13_(0.0f),
        m20_(matrix.m20_),
        m21_(matrix.m21_),
        m22_(matrix.m22_),
        m23_(0.0f)
    {
    }

    /// Copy-construct from a 4x4 matrix which is assumed to contain no projection.
    explicit Matrix3x4(const Matrix4& matrix) noexcept
       :m00_(matrix.m00_),
        m01_(matrix.m01_),
        m02_(matrix.m02_),
        m03_(matrix.m03_),
        m10_(matrix.m10_),
        m11_(matrix.m11_),
        m12_(matrix.m12_),
        m13_(matrix.m13_),
        m20_(matrix.m20_),
        m21_(matrix.m21_),
        m22_(matrix.m22_),
        m23_(matrix.m23_)
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        hn::StoreU(hn::LoadU(d, &matrix.m00_), d, &m00_);
        hn::StoreU(hn::LoadU(d, &matrix.m10_), d, &m10_);
        hn::StoreU(hn::LoadU(d, &matrix.m20_), d, &m20_);
#endif
    }

    /// Construct from values.
    Matrix3x4(float v00, float v01, float v02, float v03,
              float v10, float v11, float v12, float v13,
              float v20, float v21, float v22, float v23) noexcept :
        m00_(v00),
        m01_(v01),
        m02_(v02),
        m03_(v03),
        m10_(v10),
        m11_(v11),
        m12_(v12),
        m13_(v13),
        m20_(v20),
        m21_(v21),
        m22_(v22),
        m23_(v23)
    {
    }

    /// Construct from a float array.
    explicit Matrix3x4(const float data[]) noexcept
       :m00_(data[0]),
        m01_(data[1]),
        m02_(data[2]),
        m03_(data[3]),
        m10_(data[4]),
        m11_(data[5]),
        m12_(data[6]),
        m13_(data[7]),
        m20_(data[8]),
        m21_(data[9]),
        m22_(data[10]),
        m23_(data[11])
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        hn::StoreU(hn::LoadU(d, data), d, &m00_);
        hn::StoreU(hn::LoadU(d, data + 4), d, &m10_);
        hn::StoreU(hn::LoadU(d, data + 8), d, &m20_);
#endif
    }

    /// Construct from translation, rotation and uniform scale.
    Matrix3x4(const Vector3& translation, const Quaternion& rotation, float scale) noexcept
        : Matrix3x4(translation, rotation, Vector3(scale, scale, scale))
    {
    }

    /// Construct from translation, rotation and nonuniform scale.
    Matrix3x4(const Vector3& translation, const Quaternion& rotation, const Vector3& scale) noexcept
    {
        SetTransform(translation, rotation, scale);
    }

    /// Construct from translation vector.
    static Matrix3x4 FromTranslation(const Vector3& translation)
    {
        Matrix3x4 m;
        m.SetTranslation(translation);
        return m;
    }

    /// Construct from rotation as quaternion.
    static Matrix3x4 FromRotation(const Quaternion& rotation)
    {
        Matrix3x4 m;
        m.SetRotation(rotation.RotationMatrix());
        return m;
    }

    /// Constuct from scalar scale.
    static Matrix3x4 FromScale(float scale)
    {
        Matrix3x4 m;
        m.SetScale(scale);
        return m;
    }

    /// Constuct from vector scale.
    static Matrix3x4 FromScale(const Vector3& scale)
    {
        Matrix3x4 m;
        m.SetScale(scale);
        return m;
    }

    /// Assign from another matrix.
    Matrix3x4& operator =(const Matrix3x4& rhs) noexcept = default;

    /// Assign from a 3x3 matrix and set the extra elements to identity.
    Matrix3x4& operator =(const Matrix3& rhs) noexcept
    {
        m00_ = rhs.m00_;
        m01_ = rhs.m01_;
        m02_ = rhs.m02_;
        m03_ = 0.0f;
        m10_ = rhs.m10_;
        m11_ = rhs.m11_;
        m12_ = rhs.m12_;
        m13_ = 0.0f;
        m20_ = rhs.m20_;
        m21_ = rhs.m21_;
        m22_ = rhs.m22_;
        m23_ = 0.0f;
        return *this;
    }

    /// Assign from a 4x4 matrix which is assumed to contain no projection.
    Matrix3x4& operator =(const Matrix4& rhs) noexcept
    {
        return *this = Matrix3x4(rhs);
    }

    /// Test for equality with another matrix without epsilon.
    URHO3D_OPTIMIZED_INLINE bool operator ==(const Matrix3x4& rhs) const
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        const auto c0 = hn::Eq(hn::LoadU(d, &m00_), hn::LoadU(d, &rhs.m00_));
        const auto c1 = hn::Eq(hn::LoadU(d, &m10_), hn::LoadU(d, &rhs.m10_));
        const auto c2 = hn::Eq(hn::LoadU(d, &m20_), hn::LoadU(d, &rhs.m20_));
        return hn::AllTrue(d, hn::And(hn::And(c0, c1), c2));
#else
        const float* leftData = Data();
        const float* rightData = rhs.Data();

        for (unsigned i = 0; i < 12; ++i)
        {
            if (leftData[i] != rightData[i])
                return false;
        }

        return true;
#endif
    }

    /// Test for inequality with another matrix without epsilon.
    bool operator !=(const Matrix3x4& rhs) const { return !(*this == rhs); }

    /// Multiply a Vector3 which is assumed to represent position.
    URHO3D_OPTIMIZED_INLINE Vector3 operator *(const Vector3& rhs) const
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        Float4 c0, c1, c2, c3;
        Transpose(hn::LoadU(d, &m00_), hn::LoadU(d, &m10_), hn::LoadU(d, &m20_), hn::Zero(d), c0, c1, c2, c3);
        const Float4 r = MulColumns(c0, c1, c2, c3, hn::Set(d, rhs.x_), hn::Set(d, rhs.y_), hn::Set(d, rhs.z_));
        return ToVector3(r);
#else
        return Vector3(
            (m00_ * rhs.x_ + m01_ * rhs.y_ + m02_ * rhs.z_ + m03_),
            (m10_ * rhs.x_ + m11_ * rhs.y_ + m12_ * rhs.z_ + m13_),
            (m20_ * rhs.x_ + m21_ * rhs.y_ + m22_ * rhs.z_ + m23_)
        );
#endif
    }

    /// Multiply a Vector4.
    URHO3D_OPTIMIZED_INLINE Vector3 operator *(const Vector4& rhs) const
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        Float4 c0, c1, c2, c3;
        Transpose(hn::LoadU(d, &m00_), hn::LoadU(d, &m10_), hn::LoadU(d, &m20_), hn::Zero(d), c0, c1, c2, c3);
        const Float4 r = MulColumns(c0, c1, c2, hn::Mul(c3, hn::Set(d, rhs.w_)), hn::Set(d, rhs.x_), hn::Set(d, rhs.y_), hn::Set(d, rhs.z_));
        return ToVector3(r);
#else
        return Vector3(
            (m00_ * rhs.x_ + m01_ * rhs.y_ + m02_ * rhs.z_ + m03_ * rhs.w_),
            (m10_ * rhs.x_ + m11_ * rhs.y_ + m12_ * rhs.z_ + m13_ * rhs.w_),
            (m20_ * rhs.x_ + m21_ * rhs.y_ + m22_ * rhs.z_ + m23_ * rhs.w_)
        );
#endif
    }

    /// Add a matrix.
    URHO3D_OPTIMIZED_INLINE Matrix3x4 operator +(const Matrix3x4& rhs) const
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        Matrix3x4 ret;
        hn::StoreU(hn::Add(hn::LoadU(d, &m00_), hn::LoadU(d, &rhs.m00_)), d, &ret.m00_);
        hn::StoreU(hn::Add(hn::LoadU(d, &m10_), hn::LoadU(d, &rhs.m10_)), d, &ret.m10_);
        hn::StoreU(hn::Add(hn::LoadU(d, &m20_), hn::LoadU(d, &rhs.m20_)), d, &ret.m20_);
        return ret;
#else
        return Matrix3x4(
            m00_ + rhs.m00_,
            m01_ + rhs.m01_,
            m02_ + rhs.m02_,
            m03_ + rhs.m03_,
            m10_ + rhs.m10_,
            m11_ + rhs.m11_,
            m12_ + rhs.m12_,
            m13_ + rhs.m13_,
            m20_ + rhs.m20_,
            m21_ + rhs.m21_,
            m22_ + rhs.m22_,
            m23_ + rhs.m23_
        );
#endif
    }

    /// Subtract a matrix.
    URHO3D_OPTIMIZED_INLINE Matrix3x4 operator -(const Matrix3x4& rhs) const
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        Matrix3x4 ret;
        hn::StoreU(hn::Sub(hn::LoadU(d, &m00_), hn::LoadU(d, &rhs.m00_)), d, &ret.m00_);
        hn::StoreU(hn::Sub(hn::LoadU(d, &m10_), hn::LoadU(d, &rhs.m10_)), d, &ret.m10_);
        hn::StoreU(hn::Sub(hn::LoadU(d, &m20_), hn::LoadU(d, &rhs.m20_)), d, &ret.m20_);
        return ret;
#else
        return Matrix3x4(
            m00_ - rhs.m00_,
            m01_ - rhs.m01_,
            m02_ - rhs.m02_,
            m03_ - rhs.m03_,
            m10_ - rhs.m10_,
            m11_ - rhs.m11_,
            m12_ - rhs.m12_,
            m13_ - rhs.m13_,
            m20_ - rhs.m20_,
            m21_ - rhs.m21_,
            m22_ - rhs.m22_,
            m23_ - rhs.m23_
        );
#endif
    }

    /// Multiply with a scalar.
    URHO3D_OPTIMIZED_INLINE Matrix3x4 operator *(float rhs) const
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        const Float4 mul = hn::Set(d, rhs);
        Matrix3x4 ret;
        hn::StoreU(hn::Mul(hn::LoadU(d, &m00_), mul), d, &ret.m00_);
        hn::StoreU(hn::Mul(hn::LoadU(d, &m10_), mul), d, &ret.m10_);
        hn::StoreU(hn::Mul(hn::LoadU(d, &m20_), mul), d, &ret.m20_);
        return ret;
#else
        return Matrix3x4(
            m00_ * rhs,
            m01_ * rhs,
            m02_ * rhs,
            m03_ * rhs,
            m10_ * rhs,
            m11_ * rhs,
            m12_ * rhs,
            m13_ * rhs,
            m20_ * rhs,
            m21_ * rhs,
            m22_ * rhs,
            m23_ * rhs
        );
#endif
    }

    /// Multiply a matrix.
    URHO3D_OPTIMIZED_INLINE Matrix3x4 operator *(const Matrix3x4& rhs) const
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        const Float4 r0 = hn::LoadU(d, &rhs.m00_);
        const Float4 r1 = hn::LoadU(d, &rhs.m10_);
        const Float4 r2 = hn::LoadU(d, &rhs.m20_);
        const Float4 r3 = hn::Dup128VecFromValues(d, 0.0f, 0.0f, 0.0f, 1.0f);
        Matrix3x4 out;
        Float4 l = hn::LoadU(d, &m00_);
        hn::StoreU(MulRow(l, r0, r1, r2, hn::Mul(l, r3)), d, &out.m00_);
        l = hn::LoadU(d, &m10_);
        hn::StoreU(MulRow(l, r0, r1, r2, hn::Mul(l, r3)), d, &out.m10_);
        l = hn::LoadU(d, &m20_);
        hn::StoreU(MulRow(l, r0, r1, r2, hn::Mul(l, r3)), d, &out.m20_);
        return out;
#else
        return Matrix3x4(
            m00_ * rhs.m00_ + m01_ * rhs.m10_ + m02_ * rhs.m20_,
            m00_ * rhs.m01_ + m01_ * rhs.m11_ + m02_ * rhs.m21_,
            m00_ * rhs.m02_ + m01_ * rhs.m12_ + m02_ * rhs.m22_,
            m00_ * rhs.m03_ + m01_ * rhs.m13_ + m02_ * rhs.m23_ + m03_,
            m10_ * rhs.m00_ + m11_ * rhs.m10_ + m12_ * rhs.m20_,
            m10_ * rhs.m01_ + m11_ * rhs.m11_ + m12_ * rhs.m21_,
            m10_ * rhs.m02_ + m11_ * rhs.m12_ + m12_ * rhs.m22_,
            m10_ * rhs.m03_ + m11_ * rhs.m13_ + m12_ * rhs.m23_ + m13_,
            m20_ * rhs.m00_ + m21_ * rhs.m10_ + m22_ * rhs.m20_,
            m20_ * rhs.m01_ + m21_ * rhs.m11_ + m22_ * rhs.m21_,
            m20_ * rhs.m02_ + m21_ * rhs.m12_ + m22_ * rhs.m22_,
            m20_ * rhs.m03_ + m21_ * rhs.m13_ + m22_ * rhs.m23_ + m23_
        );
#endif
    }

    /// Multiply a 4x4 matrix.
    URHO3D_OPTIMIZED_INLINE Matrix4 operator *(const Matrix4& rhs) const
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        const Float4 r0 = hn::LoadU(d, &rhs.m00_);
        const Float4 r1 = hn::LoadU(d, &rhs.m10_);
        const Float4 r2 = hn::LoadU(d, &rhs.m20_);
        const Float4 r3 = hn::LoadU(d, &rhs.m30_);
        Matrix4 out;
        Float4 l = hn::LoadU(d, &m00_);
        hn::StoreU(MulRow(l, r0, r1, r2, hn::Mul(hn::Broadcast<3>(l), r3)), d, &out.m00_);
        l = hn::LoadU(d, &m10_);
        hn::StoreU(MulRow(l, r0, r1, r2, hn::Mul(hn::Broadcast<3>(l), r3)), d, &out.m10_);
        l = hn::LoadU(d, &m20_);
        hn::StoreU(MulRow(l, r0, r1, r2, hn::Mul(hn::Broadcast<3>(l), r3)), d, &out.m20_);
        hn::StoreU(r3, d, &out.m30_);
        return out;
#else
        return Matrix4(
            m00_ * rhs.m00_ + m01_ * rhs.m10_ + m02_ * rhs.m20_ + m03_ * rhs.m30_,
            m00_ * rhs.m01_ + m01_ * rhs.m11_ + m02_ * rhs.m21_ + m03_ * rhs.m31_,
            m00_ * rhs.m02_ + m01_ * rhs.m12_ + m02_ * rhs.m22_ + m03_ * rhs.m32_,
            m00_ * rhs.m03_ + m01_ * rhs.m13_ + m02_ * rhs.m23_ + m03_ * rhs.m33_,
            m10_ * rhs.m00_ + m11_ * rhs.m10_ + m12_ * rhs.m20_ + m13_ * rhs.m30_,
            m10_ * rhs.m01_ + m11_ * rhs.m11_ + m12_ * rhs.m21_ + m13_ * rhs.m31_,
            m10_ * rhs.m02_ + m11_ * rhs.m12_ + m12_ * rhs.m22_ + m13_ * rhs.m32_,
            m10_ * rhs.m03_ + m11_ * rhs.m13_ + m12_ * rhs.m23_ + m13_ * rhs.m33_,
            m20_ * rhs.m00_ + m21_ * rhs.m10_ + m22_ * rhs.m20_ + m23_ * rhs.m30_,
            m20_ * rhs.m01_ + m21_ * rhs.m11_ + m22_ * rhs.m21_ + m23_ * rhs.m31_,
            m20_ * rhs.m02_ + m21_ * rhs.m12_ + m22_ * rhs.m22_ + m23_ * rhs.m32_,
            m20_ * rhs.m03_ + m21_ * rhs.m13_ + m22_ * rhs.m23_ + m23_ * rhs.m33_,
            rhs.m30_,
            rhs.m31_,
            rhs.m32_,
            rhs.m33_
        );
#endif
    }

    /// Set translation elements.
    void SetTranslation(const Vector3& translation)
    {
        m03_ = translation.x_;
        m13_ = translation.y_;
        m23_ = translation.z_;
    }

    /// Set rotation elements from a 3x3 matrix.
    void SetRotation(const Matrix3& rotation)
    {
        m00_ = rotation.m00_;
        m01_ = rotation.m01_;
        m02_ = rotation.m02_;
        m10_ = rotation.m10_;
        m11_ = rotation.m11_;
        m12_ = rotation.m12_;
        m20_ = rotation.m20_;
        m21_ = rotation.m21_;
        m22_ = rotation.m22_;
    }

    /// Set scaling elements.
    void SetScale(const Vector3& scale)
    {
        m00_ = scale.x_;
        m11_ = scale.y_;
        m22_ = scale.z_;
    }

    /// Set uniform scaling elements.
    void SetScale(float scale)
    {
        m00_ = scale;
        m11_ = scale;
        m22_ = scale;
    }

    /// Return the combined rotation and scaling matrix.
    Matrix3 ToMatrix3() const
    {
        return Matrix3(
            m00_,
            m01_,
            m02_,
            m10_,
            m11_,
            m12_,
            m20_,
            m21_,
            m22_
        );
    }

    /// Convert to a 4x4 matrix by filling in an identity last row.
    URHO3D_OPTIMIZED_INLINE Matrix4 ToMatrix4() const
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        Matrix4 ret;
        hn::StoreU(hn::LoadU(d, &m00_), d, &ret.m00_);
        hn::StoreU(hn::LoadU(d, &m10_), d, &ret.m10_);
        hn::StoreU(hn::LoadU(d, &m20_), d, &ret.m20_);
        hn::StoreU(hn::Dup128VecFromValues(d, 0.0f, 0.0f, 0.0f, 1.0f), d, &ret.m30_);
        return ret;
#else
        return Matrix4(
            m00_,
            m01_,
            m02_,
            m03_,
            m10_,
            m11_,
            m12_,
            m13_,
            m20_,
            m21_,
            m22_,
            m23_,
            0.0f,
            0.0f,
            0.0f,
            1.0f
        );
#endif
    }

    /// Return the rotation matrix with scaling removed.
    Matrix3 RotationMatrix() const
    {
        Vector3 invScale(
            1.0f / sqrtf(m00_ * m00_ + m10_ * m10_ + m20_ * m20_),
            1.0f / sqrtf(m01_ * m01_ + m11_ * m11_ + m21_ * m21_),
            1.0f / sqrtf(m02_ * m02_ + m12_ * m12_ + m22_ * m22_)
        );

        if (Determinant() < 0.0f)
            invScale.x_ = -invScale.x_;

        return ToMatrix3().Scaled(invScale);
    }

    /// Return the translation part.
    Vector3 Translation() const
    {
        return Vector3(
            m03_,
            m13_,
            m23_
        );
    }

    /// Return the rotation part.
    Quaternion Rotation() const { return Quaternion(RotationMatrix()); }

    /// Return the scaling part.
    Vector3 Scale() const
    {
        const float detSign = Determinant() < 0.0f ? -1.0f : 1.0f;
        return Vector3(
            sqrtf(m00_ * m00_ + m10_ * m10_ + m20_ * m20_) * detSign,
            sqrtf(m01_ * m01_ + m11_ * m11_ + m21_ * m21_),
            sqrtf(m02_ * m02_ + m12_ * m12_ + m22_ * m22_)
        );
    }

    /// Return the scaling part with the sign. Reference rotation matrix is required to avoid ambiguity.
    Vector3 SignedScale(const Matrix3& rotation) const
    {
        return Vector3(
            rotation.m00_ * m00_ + rotation.m10_ * m10_ + rotation.m20_ * m20_,
            rotation.m01_ * m01_ + rotation.m11_ * m11_ + rotation.m21_ * m21_,
            rotation.m02_ * m02_ + rotation.m12_ * m12_ + rotation.m22_ * m22_
        );
    }

    /// Test for equality with another matrix with epsilon.
    bool Equals(const Matrix3x4& rhs, float eps = M_EPSILON) const
    {
        const float* leftData = Data();
        const float* rightData = rhs.Data();

        for (unsigned i = 0; i < 12; ++i)
        {
            if (!Urho3D::Equals(leftData[i], rightData[i], eps))
                return false;
        }

        return true;
    }

    /// Return decomposition to translation, rotation and scale.
    void Decompose(Vector3& translation, Quaternion& rotation, Vector3& scale) const;

    /// Return determinant.
    float Determinant() const;

    /// Return inverse.
    Matrix3x4 Inverse() const;

    /// Return float data.
    const float* Data() const { return &m00_; }

    /// Return matrix element.
    float Element(unsigned i, unsigned j) const { return Data()[i * 4 + j]; }

    /// Return matrix row.
    Vector4 Row(unsigned i) const { return Vector4(Element(i, 0), Element(i, 1), Element(i, 2), Element(i, 3)); }

    /// Return matrix column.
    Vector3 Column(unsigned j) const { return Vector3(Element(0, j), Element(1, j), Element(2, j)); }

    /// Return whether any element is NaN.
    bool IsNaN() const
    {
        const float* data = Data();
        for (unsigned i = 0; i < 12; ++i)
        {
            if (Urho3D::IsNaN(data[i]))
                return true;
        }
        return false;
    }

    /// Return whether any element is Inf.
    bool IsInf() const
    {
        const float* data = Data();
        for (unsigned i = 0; i < 12; ++i)
        {
            if (Urho3D::IsInf(data[i]))
                return true;
        }
        return false;
    }

    /// Return as string.
    ea::string ToString() const;

    /// Return hash value for HashSet & HashMap.
    unsigned ToHash() const
    {
        unsigned hash = 37;
        for (int i = 0; i < 3 * 4; i++)
            hash = 37 * hash + FloatToRawIntBits(Data()[i]);
        return hash;
    }

    float m00_;
    float m01_;
    float m02_;
    float m03_;
    float m10_;
    float m11_;
    float m12_;
    float m13_;
    float m20_;
    float m21_;
    float m22_;
    float m23_;

    /// Zero matrix.
    static const Matrix3x4 ZERO;
    /// Identity matrix.
    static const Matrix3x4 IDENTITY;

private:
    /// Body of the constructor, because URHO3D_OPTIMIZED_INLINE does not support constructors.
    URHO3D_OPTIMIZED_INLINE void SetTransform(const Vector3& translation, const Quaternion& rotation, const Vector3& scale)
    {
#if URHO3D_SIMD
        const float x2 = rotation.x_ + rotation.x_;
        const float y2 = rotation.y_ + rotation.y_;
        const float z2 = rotation.z_ + rotation.z_;
        const float xx = rotation.x_ * x2;
        const float xy = rotation.x_ * y2;
        const float xz = rotation.x_ * z2;
        const float yy = rotation.y_ * y2;
        const float yz = rotation.y_ * z2;
        const float zz = rotation.z_ * z2;
        const float wx = rotation.w_ * x2;
        const float wy = rotation.w_ * y2;
        const float wz = rotation.w_ * z2;

        // Store full rows, so the next SIMD load does not wait for separate elements
        using namespace Simd;
        const auto d = Float4Tag;
        const Float4 s = hn::Dup128VecFromValues(d, scale.x_, scale.y_, scale.z_, 1.0f);
        hn::StoreU(hn::Mul(hn::Dup128VecFromValues(d, 1.0f - (yy + zz), xy - wz, xz + wy, translation.x_), s), d, &m00_);
        hn::StoreU(hn::Mul(hn::Dup128VecFromValues(d, xy + wz, 1.0f - (xx + zz), yz - wx, translation.y_), s), d, &m10_);
        hn::StoreU(hn::Mul(hn::Dup128VecFromValues(d, xz - wy, yz + wx, 1.0f - (xx + yy), translation.z_), s), d, &m20_);
#else
        SetRotation(rotation.RotationMatrix().Scaled(scale));
        SetTranslation(translation);
#endif
    }
};

/// Multiply a 3x4 matrix with a scalar.
inline Matrix3x4 operator *(float lhs, const Matrix3x4& rhs) { return rhs * lhs; }

}

URHO3D_END_OPTIMIZED
