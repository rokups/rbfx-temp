// Copyright (c) 2008-2022 the Urho3D project.
// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once

#include "Urho3D/Core/Macros.h"
#include "Urho3D/Math/Quaternion.h"
#include "Urho3D/Math/Vector4.h"

#include "Urho3D/Math/Simd.h"

URHO3D_BEGIN_OPTIMIZED

namespace Urho3D
{

class Matrix3x4;

/// 4x4 matrix for arbitrary linear transforms including projection.
class URHO3D_API Matrix4
{
public:
    /// Construct an identity matrix.
    Matrix4() noexcept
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
        m23_(0.0f),
        m30_(0.0f),
        m31_(0.0f),
        m32_(0.0f),
        m33_(1.0f)
    {
    }

    /// Copy-construct from another matrix.
    Matrix4(const Matrix4& matrix) noexcept = default;

    /// Copy-construct from a 3x3 matrix and set the extra elements to identity.
    explicit Matrix4(const Matrix3& matrix) noexcept :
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
        m23_(0.0f),
        m30_(0.0f),
        m31_(0.0f),
        m32_(0.0f),
        m33_(1.0f)
    {
    }

    /// Construct from values.
    Matrix4(float v00, float v01, float v02, float v03,
            float v10, float v11, float v12, float v13,
            float v20, float v21, float v22, float v23,
            float v30, float v31, float v32, float v33) noexcept :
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
        m23_(v23),
        m30_(v30),
        m31_(v31),
        m32_(v32),
        m33_(v33)
    {
    }

    /// Construct from a float array.
    explicit Matrix4(const float data[]) noexcept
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
        m23_(data[11]),
        m30_(data[12]),
        m31_(data[13]),
        m32_(data[14]),
        m33_(data[15])
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        hn::StoreU(hn::LoadU(d, data), d, &m00_);
        hn::StoreU(hn::LoadU(d, data + 4), d, &m10_);
        hn::StoreU(hn::LoadU(d, data + 8), d, &m20_);
        hn::StoreU(hn::LoadU(d, data + 12), d, &m30_);
#endif
    }

    /// Assign from another matrix.
    URHO3D_OPTIMIZED_INLINE Matrix4& operator =(const Matrix4& rhs) noexcept
    {
#if URHO3D_SIMD
        // MSVC compiles default assignment to slow string instructions in debug builds
        using namespace Simd;
        const auto d = Float4Tag;
        hn::StoreU(hn::LoadU(d, &rhs.m00_), d, &m00_);
        hn::StoreU(hn::LoadU(d, &rhs.m10_), d, &m10_);
        hn::StoreU(hn::LoadU(d, &rhs.m20_), d, &m20_);
        hn::StoreU(hn::LoadU(d, &rhs.m30_), d, &m30_);
#else
        m00_ = rhs.m00_;
        m01_ = rhs.m01_;
        m02_ = rhs.m02_;
        m03_ = rhs.m03_;
        m10_ = rhs.m10_;
        m11_ = rhs.m11_;
        m12_ = rhs.m12_;
        m13_ = rhs.m13_;
        m20_ = rhs.m20_;
        m21_ = rhs.m21_;
        m22_ = rhs.m22_;
        m23_ = rhs.m23_;
        m30_ = rhs.m30_;
        m31_ = rhs.m31_;
        m32_ = rhs.m32_;
        m33_ = rhs.m33_;
#endif
        return *this;
    }

    /// Assign from a 3x3 matrix. Set the extra elements to identity.
    Matrix4& operator =(const Matrix3& rhs) noexcept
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
        m30_ = 0.0f;
        m31_ = 0.0f;
        m32_ = 0.0f;
        m33_ = 1.0f;
        return *this;
    }

    /// Test for equality with another matrix without epsilon.
    URHO3D_OPTIMIZED_INLINE bool operator ==(const Matrix4& rhs) const
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        const auto c0 = hn::Eq(hn::LoadU(d, &m00_), hn::LoadU(d, &rhs.m00_));
        const auto c1 = hn::Eq(hn::LoadU(d, &m10_), hn::LoadU(d, &rhs.m10_));
        const auto c2 = hn::Eq(hn::LoadU(d, &m20_), hn::LoadU(d, &rhs.m20_));
        const auto c3 = hn::Eq(hn::LoadU(d, &m30_), hn::LoadU(d, &rhs.m30_));
        return hn::AllTrue(d, hn::And(hn::And(c0, c1), hn::And(c2, c3)));
#else
        const float* leftData = Data();
        const float* rightData = rhs.Data();

        for (unsigned i = 0; i < 16; ++i)
        {
            if (leftData[i] != rightData[i])
                return false;
        }

        return true;
#endif
    }

    /// Test for inequality with another matrix without epsilon.
    bool operator !=(const Matrix4& rhs) const { return !(*this == rhs); }

    /// Multiply a Vector3 which is assumed to represent position.
    URHO3D_OPTIMIZED_INLINE Vector3 operator *(const Vector3& rhs) const
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        Float4 c0, c1, c2, c3;
        Simd::Transpose(hn::LoadU(d, &m00_), hn::LoadU(d, &m10_), hn::LoadU(d, &m20_), hn::LoadU(d, &m30_), c0, c1, c2, c3);
        const Float4 r = MulColumns(c0, c1, c2, c3, hn::Set(d, rhs.x_), hn::Set(d, rhs.y_), hn::Set(d, rhs.z_));
        return ToVector3(hn::Div(r, hn::Broadcast<3>(r)));
#else
        float invW = 1.0f / (m30_ * rhs.x_ + m31_ * rhs.y_ + m32_ * rhs.z_ + m33_);

        return Vector3(
            (m00_ * rhs.x_ + m01_ * rhs.y_ + m02_ * rhs.z_ + m03_) * invW,
            (m10_ * rhs.x_ + m11_ * rhs.y_ + m12_ * rhs.z_ + m13_) * invW,
            (m20_ * rhs.x_ + m21_ * rhs.y_ + m22_ * rhs.z_ + m23_) * invW
        );
#endif
    }

    /// Multiply a Vector4.
    URHO3D_OPTIMIZED_INLINE Vector4 operator *(const Vector4& rhs) const
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        Float4 c0, c1, c2, c3;
        Simd::Transpose(hn::LoadU(d, &m00_), hn::LoadU(d, &m10_), hn::LoadU(d, &m20_), hn::LoadU(d, &m30_), c0, c1, c2, c3);
        const Float4 r = MulColumns(c0, c1, c2, hn::Mul(c3, hn::Set(d, rhs.w_)), hn::Set(d, rhs.x_), hn::Set(d, rhs.y_), hn::Set(d, rhs.z_));
        Vector4 ret;
        hn::StoreU(r, d, &ret.x_);
        return ret;
#else
        return Vector4(
            m00_ * rhs.x_ + m01_ * rhs.y_ + m02_ * rhs.z_ + m03_ * rhs.w_,
            m10_ * rhs.x_ + m11_ * rhs.y_ + m12_ * rhs.z_ + m13_ * rhs.w_,
            m20_ * rhs.x_ + m21_ * rhs.y_ + m22_ * rhs.z_ + m23_ * rhs.w_,
            m30_ * rhs.x_ + m31_ * rhs.y_ + m32_ * rhs.z_ + m33_ * rhs.w_
        );
#endif
    }

    /// Add a matrix.
    URHO3D_OPTIMIZED_INLINE Matrix4 operator +(const Matrix4& rhs) const
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        Matrix4 ret;
        hn::StoreU(hn::Add(hn::LoadU(d, &m00_), hn::LoadU(d, &rhs.m00_)), d, &ret.m00_);
        hn::StoreU(hn::Add(hn::LoadU(d, &m10_), hn::LoadU(d, &rhs.m10_)), d, &ret.m10_);
        hn::StoreU(hn::Add(hn::LoadU(d, &m20_), hn::LoadU(d, &rhs.m20_)), d, &ret.m20_);
        hn::StoreU(hn::Add(hn::LoadU(d, &m30_), hn::LoadU(d, &rhs.m30_)), d, &ret.m30_);
        return ret;
#else
        return Matrix4(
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
            m23_ + rhs.m23_,
            m30_ + rhs.m30_,
            m31_ + rhs.m31_,
            m32_ + rhs.m32_,
            m33_ + rhs.m33_
        );
#endif
    }

    /// Subtract a matrix.
    URHO3D_OPTIMIZED_INLINE Matrix4 operator -(const Matrix4& rhs) const
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        Matrix4 ret;
        hn::StoreU(hn::Sub(hn::LoadU(d, &m00_), hn::LoadU(d, &rhs.m00_)), d, &ret.m00_);
        hn::StoreU(hn::Sub(hn::LoadU(d, &m10_), hn::LoadU(d, &rhs.m10_)), d, &ret.m10_);
        hn::StoreU(hn::Sub(hn::LoadU(d, &m20_), hn::LoadU(d, &rhs.m20_)), d, &ret.m20_);
        hn::StoreU(hn::Sub(hn::LoadU(d, &m30_), hn::LoadU(d, &rhs.m30_)), d, &ret.m30_);
        return ret;
#else
        return Matrix4(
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
            m23_ - rhs.m23_,
            m30_ - rhs.m30_,
            m31_ - rhs.m31_,
            m32_ - rhs.m32_,
            m33_ - rhs.m33_
        );
#endif
    }

    /// Multiply with a scalar.
    URHO3D_OPTIMIZED_INLINE Matrix4 operator *(float rhs) const
    {
#if URHO3D_SIMD
        using namespace Simd;
        const auto d = Float4Tag;
        const Float4 mul = hn::Set(d, rhs);
        Matrix4 ret;
        hn::StoreU(hn::Mul(hn::LoadU(d, &m00_), mul), d, &ret.m00_);
        hn::StoreU(hn::Mul(hn::LoadU(d, &m10_), mul), d, &ret.m10_);
        hn::StoreU(hn::Mul(hn::LoadU(d, &m20_), mul), d, &ret.m20_);
        hn::StoreU(hn::Mul(hn::LoadU(d, &m30_), mul), d, &ret.m30_);
        return ret;
#else
        return Matrix4(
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
            m23_ * rhs,
            m30_ * rhs,
            m31_ * rhs,
            m32_ * rhs,
            m33_ * rhs
        );
#endif
    }

    /// Multiply a matrix.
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
        l = hn::LoadU(d, &m30_);
        hn::StoreU(MulRow(l, r0, r1, r2, hn::Mul(hn::Broadcast<3>(l), r3)), d, &out.m30_);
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
            m30_ * rhs.m00_ + m31_ * rhs.m10_ + m32_ * rhs.m20_ + m33_ * rhs.m30_,
            m30_ * rhs.m01_ + m31_ * rhs.m11_ + m32_ * rhs.m21_ + m33_ * rhs.m31_,
            m30_ * rhs.m02_ + m31_ * rhs.m12_ + m32_ * rhs.m22_ + m33_ * rhs.m32_,
            m30_ * rhs.m03_ + m31_ * rhs.m13_ + m32_ * rhs.m23_ + m33_ * rhs.m33_
        );
#endif
    }

    /// Multiply with a 3x4 matrix.
    Matrix4 operator *(const Matrix3x4& rhs) const;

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

    /// Return the rotation matrix with scaling removed.
    Matrix3 RotationMatrix() const
    {
        Vector3 invScale(
            1.0f / sqrtf(m00_ * m00_ + m10_ * m10_ + m20_ * m20_),
            1.0f / sqrtf(m01_ * m01_ + m11_ * m11_ + m21_ * m21_),
            1.0f / sqrtf(m02_ * m02_ + m12_ * m12_ + m22_ * m22_)
        );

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
        return Vector3(
            sqrtf(m00_ * m00_ + m10_ * m10_ + m20_ * m20_),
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

    /// Return transposed.
    URHO3D_OPTIMIZED_INLINE Matrix4 Transpose() const
    {
        Matrix4 out;
        BulkTranspose(&out.m00_, &m00_, 1);
        return out;
    }

    /// Test for equality with another matrix with epsilon.
    bool Equals(const Matrix4& rhs, float eps = M_EPSILON) const
    {
        const float* leftData = Data();
        const float* rightData = rhs.Data();

        for (unsigned i = 0; i < 16; ++i)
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
    Matrix4 Inverse() const;

    /// Return float data.
    const float* Data() const { return &m00_; }

    /// Return matrix element.
    float Element(unsigned i, unsigned j) const { return Data()[i * 4 + j]; }

    /// Return matrix row.
    Vector4 Row(unsigned i) const { return Vector4(Element(i, 0), Element(i, 1), Element(i, 2), Element(i, 3)); }

    /// Return matrix column.
    Vector4 Column(unsigned j) const { return Vector4(Element(0, j), Element(1, j), Element(2, j), Element(3, j)); }

    /// Return whether any element is NaN.
    bool IsNaN() const
    {
        const float* data = Data();
        for (unsigned i = 0; i < 16; ++i)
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
        for (unsigned i = 0; i < 16; ++i)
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
        for (int i = 0; i < 4 * 4; i++)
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
    float m30_;
    float m31_;
    float m32_;
    float m33_;

    /// Bulk transpose matrices.
    URHO3D_OPTIMIZED_INLINE static void BulkTranspose(float dest[], const float src[], unsigned count)
    {
#if URHO3D_SIMD
        for (unsigned i = 0; i < count; ++i)
        {
            using namespace Simd;
            const auto d = Float4Tag;
            Float4 c0, c1, c2, c3;
            Simd::Transpose(hn::LoadU(d, src), hn::LoadU(d, src + 4), hn::LoadU(d, src + 8), hn::LoadU(d, src + 12),
                c0, c1, c2, c3);
            hn::StoreU(c0, d, dest);
            hn::StoreU(c1, d, dest + 4);
            hn::StoreU(c2, d, dest + 8);
            hn::StoreU(c3, d, dest + 12);
            dest += 16;
            src += 16;
        }
#else
        for (unsigned i = 0; i < count; ++i)
        {
            dest[0] = src[0];
            dest[1] = src[4];
            dest[2] = src[8];
            dest[3] = src[12];
            dest[4] = src[1];
            dest[5] = src[5];
            dest[6] = src[9];
            dest[7] = src[13];
            dest[8] = src[2];
            dest[9] = src[6];
            dest[10] = src[10];
            dest[11] = src[14];
            dest[12] = src[3];
            dest[13] = src[7];
            dest[14] = src[11];
            dest[15] = src[15];
            dest += 16;
            src += 16;
        }
#endif
    }

    /// Zero matrix.
    static const Matrix4 ZERO;
    /// Identity matrix.
    static const Matrix4 IDENTITY;
};

/// Multiply a 4x4 matrix with a scalar.
inline Matrix4 operator *(float lhs, const Matrix4& rhs) { return rhs * lhs; }

}

URHO3D_END_OPTIMIZED
