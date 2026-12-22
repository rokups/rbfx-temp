// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

// Compare each vectorized math operation to a scalar reference.

#include "../CommonUtils.h"

#include <Urho3D/Math/BoundingBox.h>
#include <Urho3D/Math/Matrix3x4.h>

#include <limits>

using namespace Urho3D;

namespace
{

const float quietNaN = std::numeric_limits<float>::quiet_NaN();

const float dataA[16] = {1.5f, -2.25f, 0.5f, 3.0f, 0.75f, 2.0f, -1.25f, -4.0f,
    -0.5f, 1.75f, 2.5f, 5.0f, 0.1f, -0.2f, 0.3f, 2.0f};
const float dataB[16] = {0.25f, 1.0f, -3.0f, 2.0f, 4.0f, -0.75f, 0.5f, 1.25f,
    1.5f, 2.25f, -1.0f, -2.5f, -0.3f, 0.4f, 0.15f, 1.5f};

void CheckFloats(const float* actual, const float* expected, unsigned count)
{
    for (unsigned i = 0; i < count; ++i)
    {
        INFO("element " << i);
        CHECK(Abs(actual[i] - expected[i]) <= 1e-5f * Max(1.0f, Abs(expected[i])));
    }
}

void Check(const Vector3& actual, const Vector3& expected) { CheckFloats(actual.Data(), expected.Data(), 3); }
void Check(const Vector4& actual, const Vector4& expected) { CheckFloats(actual.Data(), expected.Data(), 4); }
void Check(const Quaternion& actual, const Quaternion& expected) { CheckFloats(actual.Data(), expected.Data(), 4); }
void Check(const Matrix3x4& actual, const float* expected) { CheckFloats(actual.Data(), expected, 12); }
void Check(const Matrix4& actual, const float* expected) { CheckFloats(actual.Data(), expected, 16); }

/// Scalar row-major 4x4 product.
ea::array<float, 16> Multiply(const float* a, const float* b)
{
    ea::array<float, 16> result{};
    for (unsigned row = 0; row < 4; ++row)
    {
        for (unsigned column = 0; column < 4; ++column)
        {
            for (unsigned k = 0; k < 4; ++k)
                result[row * 4 + column] += a[row * 4 + k] * b[k * 4 + column];
        }
    }
    return result;
}

/// Scalar row-major matrix and column vector product.
Vector4 Multiply(const float* m, const Vector4& v, unsigned rows)
{
    float result[4]{};
    for (unsigned row = 0; row < rows; ++row)
        result[row] = m[row * 4] * v.x_ + m[row * 4 + 1] * v.y_ + m[row * 4 + 2] * v.z_ + m[row * 4 + 3] * v.w_;
    return Vector4(result);
}

Vector3 Xyz(const Vector4& v) { return {v.x_, v.y_, v.z_}; }

template <class T> void CheckEquality(unsigned count)
{
    const T base(dataA);
    CHECK(base == T(dataA));
    CHECK_FALSE(base != T(dataA));

    float data[16];
    for (unsigned i = 0; i < count; ++i)
    {
        INFO("element " << i);
        ea::copy_n(dataA, 16, data);

        data[i] += 1.0f;
        CHECK(T(data) != base);
        CHECK_FALSE(T(data) == base);

        data[i] = quietNaN;
        const T withNaN(data);
        CHECK(withNaN != withNaN);
        CHECK_FALSE(withNaN == withNaN);

        data[i] = 0.0f;
        const T positiveZero(data);
        data[i] = -0.0f;
        CHECK(positiveZero == T(data));
    }
}

} // namespace

TEST_CASE("SIMD Quaternion matches scalar reference")
{
    const Quaternion a(0.9f, -0.3f, 0.5f, 1.2f);
    const Quaternion b(-0.4f, 1.1f, 0.7f, -0.2f);

    Check(a + b, {a.w_ + b.w_, a.x_ + b.x_, a.y_ + b.y_, a.z_ + b.z_});
    Check(a - b, {a.w_ - b.w_, a.x_ - b.x_, a.y_ - b.y_, a.z_ - b.z_});
    Check(-a, {-a.w_, -a.x_, -a.y_, -a.z_});
    Check(a * 2.5f, {a.w_ * 2.5f, a.x_ * 2.5f, a.y_ * 2.5f, a.z_ * 2.5f});

    Quaternion sum = a;
    sum += b;
    Check(sum, {a.w_ + b.w_, a.x_ + b.x_, a.y_ + b.y_, a.z_ + b.z_});
    Quaternion scaled = a;
    scaled *= -1.5f;
    Check(scaled, {a.w_ * -1.5f, a.x_ * -1.5f, a.y_ * -1.5f, a.z_ * -1.5f});

    Check(a * b, {
        a.w_ * b.w_ - a.x_ * b.x_ - a.y_ * b.y_ - a.z_ * b.z_,
        a.w_ * b.x_ + a.x_ * b.w_ + a.y_ * b.z_ - a.z_ * b.y_,
        a.w_ * b.y_ + a.y_ * b.w_ + a.z_ * b.x_ - a.x_ * b.z_,
        a.w_ * b.z_ + a.z_ * b.w_ + a.x_ * b.y_ - a.y_ * b.x_});

    const Quaternion unit(0.5f, -0.1f, 0.7f, 0.5f);
    const Vector3 v(1.5f, -2.0f, 3.25f);
    Check(unit * v, unit.RotationMatrix() * v);

    const float dot = a.w_ * b.w_ + a.x_ * b.x_ + a.y_ * b.y_ + a.z_ * b.z_;
    const float lengthSquared = a.w_ * a.w_ + a.x_ * a.x_ + a.y_ * a.y_ + a.z_ * a.z_;
    CHECK(a.DotProduct(b) == Catch::Approx(dot));
    CHECK(a.LengthSquared() == Catch::Approx(lengthSquared));
    Check(a.Conjugate(), {a.w_, -a.x_, -a.y_, -a.z_});

    const float invLength = 1.0f / sqrtf(lengthSquared);
    const Quaternion normalized(a.w_ * invLength, a.x_ * invLength, a.y_ * invLength, a.z_ * invLength);
    Check(a.Normalized(), normalized);
    Quaternion inPlace = a;
    inPlace.Normalize();
    Check(inPlace, normalized);

    Check(a.Inverse(),
        {a.w_ / lengthSquared, -a.x_ / lengthSquared, -a.y_ / lengthSquared, -a.z_ / lengthSquared});

    const Quaternion zero(0.0f, 0.0f, 0.0f, 0.0f);
    CHECK(zero.Normalized() == zero);
    CHECK(zero.Inverse() == Quaternion::IDENTITY);

    CheckEquality<Quaternion>(4);
}

TEST_CASE("SIMD Matrix4 matches scalar reference")
{
    const Matrix4 a(dataA);
    const Matrix4 b(dataB);

    float sum[16], difference[16], scaled[16], transposed[16], transposedB[16];
    for (unsigned i = 0; i < 16; ++i)
    {
        sum[i] = dataA[i] + dataB[i];
        difference[i] = dataA[i] - dataB[i];
        scaled[i] = dataA[i] * -1.75f;
        transposed[i] = dataA[i % 4 * 4 + i / 4];
        transposedB[i] = dataB[i % 4 * 4 + i / 4];
    }
    Check(a + b, sum);
    Check(a - b, difference);
    Check(a * -1.75f, scaled);
    Check(a.Transpose(), transposed);

    float source[32], dest[32];
    ea::copy_n(dataA, 16, source);
    ea::copy_n(dataB, 16, source + 16);
    Matrix4::BulkTranspose(dest, source, 2);
    CheckFloats(dest, transposed, 16);
    CheckFloats(dest + 16, transposedB, 16);

    Check(a * b, Multiply(dataA, dataB).data());

    float affine[16];
    ea::copy_n(dataB, 12, affine);
    ea::copy_n(Matrix4::IDENTITY.Data() + 12, 4, affine + 12);
    Check(a * Matrix3x4(dataB), Multiply(dataA, affine).data());

    const Vector4 v4(1.5f, -2.0f, 3.25f, 0.5f);
    Check(a * v4, Multiply(dataA, v4, 4));

    const Vector4 h = Multiply(dataA, Vector4(1.5f, -2.0f, 3.25f, 1.0f), 4);
    Check(a * Vector3(1.5f, -2.0f, 3.25f), Vector3(h.x_ / h.w_, h.y_ / h.w_, h.z_ / h.w_));

    CheckEquality<Matrix4>(16);
}

TEST_CASE("SIMD Matrix3x4 matches scalar reference")
{
    const Matrix3x4 a(dataA);
    const Matrix3x4 b(dataB);
    Check(a, dataA);

    float fullA[16], fullB[16];
    ea::copy_n(dataA, 12, fullA);
    ea::copy_n(dataB, 12, fullB);
    ea::copy_n(Matrix4::IDENTITY.Data() + 12, 4, fullA + 12);
    ea::copy_n(Matrix4::IDENTITY.Data() + 12, 4, fullB + 12);

    float sum[12], difference[12], scaled[12];
    for (unsigned i = 0; i < 12; ++i)
    {
        sum[i] = dataA[i] + dataB[i];
        difference[i] = dataA[i] - dataB[i];
        scaled[i] = dataA[i] * -1.75f;
    }
    Check(a + b, sum);
    Check(a - b, difference);
    Check(a * -1.75f, scaled);

    Check(a * b, Multiply(fullA, fullB).data());
    Check(a * Matrix4(dataB), Multiply(fullA, dataB).data());

    const Vector3 v3(1.5f, -2.0f, 3.25f);
    const Vector4 v4(1.5f, -2.0f, 3.25f, 0.5f);
    Check(a * v3, Xyz(Multiply(dataA, Vector4(v3, 1.0f), 3)));
    Check(a * v4, Xyz(Multiply(dataA, v4, 3)));

    Check(a.ToMatrix4(), fullA);
    Check(Matrix3x4(Matrix4(dataB)), dataB);
    Matrix3x4 assigned;
    assigned = Matrix4(dataB);
    Check(assigned, dataB);

    const Vector3 t(1.0f, -2.0f, 3.0f);
    const Quaternion q(0.5f, -0.1f, 0.7f, 0.5f);
    const Vector3 s(1.5f, 2.0f, 0.5f);
    const Matrix3 r = q.RotationMatrix();
    const float uniform[12] = {
        r.m00_ * 2.5f, r.m01_ * 2.5f, r.m02_ * 2.5f, t.x_,
        r.m10_ * 2.5f, r.m11_ * 2.5f, r.m12_ * 2.5f, t.y_,
        r.m20_ * 2.5f, r.m21_ * 2.5f, r.m22_ * 2.5f, t.z_};
    const float nonUniform[12] = {
        r.m00_ * s.x_, r.m01_ * s.y_, r.m02_ * s.z_, t.x_,
        r.m10_ * s.x_, r.m11_ * s.y_, r.m12_ * s.z_, t.y_,
        r.m20_ * s.x_, r.m21_ * s.y_, r.m22_ * s.z_, t.z_};
    Check(Matrix3x4(t, q, 2.5f), uniform);
    Check(Matrix3x4(t, q, s), nonUniform);

    CheckEquality<Matrix3x4>(12);
}

TEST_CASE("SIMD BoundingBox matches scalar reference")
{
    BoundingBox box(Vector3(-1.0f, -2.0f, -3.0f), Vector3(4.0f, 5.0f, 6.0f));

    box.Merge(Vector3(-7.0f, 8.0f, 1.0f));
    Check(box.min_, Vector3(-7.0f, -2.0f, -3.0f));
    Check(box.max_, Vector3(4.0f, 8.0f, 6.0f));

    box.Merge(BoundingBox(Vector3(0.0f, -9.0f, 2.0f), Vector3(10.0f, 0.0f, 11.0f)));
    Check(box.min_, Vector3(-7.0f, -9.0f, -3.0f));
    Check(box.max_, Vector3(10.0f, 8.0f, 11.0f));

    const BoundingBox before = box;
    const Matrix3x4 transform(dataB);
    BoundingBox expected;
    expected.min_ = Vector3(M_INFINITY, M_INFINITY, M_INFINITY);
    expected.max_ = -expected.min_;
    for (unsigned i = 0; i < 8; ++i)
    {
        const Vector4 corner((i & 1) ? before.max_.x_ : before.min_.x_, (i & 2) ? before.max_.y_ : before.min_.y_,
            (i & 4) ? before.max_.z_ : before.min_.z_, 1.0f);
        const Vector3 point = Xyz(Multiply(dataB, corner, 3));
        expected.min_ = VectorMin(expected.min_, point);
        expected.max_ = VectorMax(expected.max_, point);
    }
    const BoundingBox transformed = before.Transformed(transform);
    Check(transformed.min_, expected.min_);
    Check(transformed.max_, expected.max_);

    box.Clear();
    CHECK_FALSE(box.Defined());
}
