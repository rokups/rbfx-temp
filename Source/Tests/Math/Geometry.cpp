// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Math/Polyhedron.h>
#include <Urho3D/Math/Ray.h>
#include <Urho3D/Math/Sphere.h>

TEST_CASE("Ray does not hit a sphere behind the origin")
{
    const Ray ray{Vector3::ZERO, Vector3::FORWARD};
    CHECK(ray.HitDistance(Sphere{{0.0f, 0.0f, -10.0f}, 1.0f}) == M_INFINITY);
    CHECK(ray.HitDistance(Sphere{{0.0f, 0.0f, 10.0f}, 1.0f}) == Catch::Approx(9.0f));
}

TEST_CASE("Sphere merge of equal spheres keeps the sphere")
{
    Sphere sphere{Vector3::ONE, 2.0f};
    sphere.Merge(Sphere{Vector3::ONE, 2.0f});
    CHECK(sphere.center_ == Vector3::ONE);
    CHECK(sphere.radius_ == 2.0f);
}

TEST_CASE("Sphere intersection circle can be behind the center")
{
    const Sphere sphere{Vector3::ZERO, 1.0f};
    const Circle circle = sphere.Intersect(Sphere{{1.5f, 0.0f, 0.0f}, 2.0f});
    CHECK(circle.center_.Equals({-0.25f, 0.0f, 0.0f}));
    CHECK(circle.radius_ == Catch::Approx(Sqrt(1.0f - 0.25f * 0.25f)));

    const Circle concentric = sphere.Intersect(Sphere{Vector3::ZERO, 2.0f});
    CHECK_FALSE(concentric.IsValid());
    CHECK(concentric.center_ == Vector3::ZERO);
}

TEST_CASE("Polyhedron clip of a box corner adds a triangle cap")
{
    Polyhedron polyhedron{BoundingBox{-1.0f, 1.0f}};
    polyhedron.Clip(Plane{-Vector3::ONE.Normalized(), Vector3::ONE * 0.8f});
    CHECK(polyhedron.faces_.size() == 7);
}

TEST_CASE("Transform of an undefined bounding box keeps it undefined")
{
    const BoundingBox box = BoundingBox{}.Transformed(Matrix3x4{Vector3::ONE, Quaternion::IDENTITY, 2.0f});
    CHECK_FALSE(box.Defined());
}

TEST_CASE("Empty IntRect has no points")
{
    for (const IntRect& rect : {IntRect{0, 0, 0, 5}, IntRect{0, 0, 5, 0}, IntRect{2, 2, 0, 0}})
        CHECK(begin(rect) == end(rect));
}

TEST_CASE("Sphere of no vertices is undefined")
{
    const Vector3 vertex;
    CHECK_FALSE(Sphere{&vertex, 0}.Defined());

    Sphere sphere{Vector3::ONE, 2.0f};
    sphere.Define(&vertex, 0);
    CHECK_FALSE(sphere.Defined());
}

TEST_CASE("IntRects that only touch are outside")
{
    const IntRect rect{0, 0, 10, 10};
    CHECK(rect.IsInside(IntRect{-5, 0, 0, 10}) == OUTSIDE);
    CHECK(rect.IsInside(IntRect{0, -5, 10, 0}) == OUTSIDE);
    CHECK(rect.IsInside(IntRect{10, 0, 15, 10}) == OUTSIDE);
    CHECK(rect.IsInside(IntRect{-5, 0, 1, 10}) == INTERSECTS);
    CHECK(rect.IsInside(rect) == INSIDE);
}

TEST_CASE("Hue of a color above one uses clipped channels")
{
    CHECK(Color{0.0f, 0.5f, 2.0f}.Hue() == Catch::Approx(Color{0.0f, 0.5f, 1.0f}.Hue()));
    CHECK(Color{0.5f, 2.0f, 0.0f}.Hue() == Catch::Approx(Color{0.5f, 1.0f, 0.0f}.Hue()));
}

TEST_CASE("Rotation of a mirrored Matrix4 matches Matrix3x4")
{
    const Matrix3x4 transform{Vector3::ZERO, Quaternion{30.0f, Vector3::UP}, Vector3{-1.0f, 1.0f, 1.0f}};
    CHECK(transform.ToMatrix4().Rotation().Equivalent(transform.Rotation()));
    CHECK(transform.ToMatrix4().RotationMatrix().Equals(transform.RotationMatrix()));
}

TEST_CASE("Negative and positive zero have the same hash")
{
    CHECK(MakeHash(-0.0f) == MakeHash(0.0f));
    CHECK(MakeHash(-0.0) == MakeHash(0.0));
    CHECK(MakeHash(Vector3{-0.0f, 0.0f, 0.0f}) == MakeHash(Vector3::ZERO));
}
