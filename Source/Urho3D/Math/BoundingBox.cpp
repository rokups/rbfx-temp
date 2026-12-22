// Copyright (c) 2008-2022 the Urho3D project.
// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "Urho3D/Precompiled.h"

#include "Urho3D/Math/Frustum.h"
#include "Urho3D/Math/Polyhedron.h"

#include "Urho3D/DebugNew.h"

URHO3D_BEGIN_OPTIMIZED

namespace Urho3D
{

void BoundingBox::Define(const Vector3* vertices, unsigned count)
{
    Clear();

    if (!count)
        return;

    Merge(vertices, count);
}

void BoundingBox::Define(const Frustum& frustum)
{
    Clear();
    Define(frustum.vertices_, NUM_FRUSTUM_VERTICES);
}

void BoundingBox::Define(const Polyhedron& poly)
{
    Clear();
    Merge(poly);
}

void BoundingBox::Define(const Sphere& sphere)
{
    const Vector3& center = sphere.center_;
    float radius = sphere.radius_;

    min_ = center + Vector3(-radius, -radius, -radius);
    max_ = center + Vector3(radius, radius, radius);
}

void BoundingBox::Merge(const Vector3* vertices, unsigned count)
{
    while (count--)
        Merge(*vertices++);
}

void BoundingBox::Merge(const Frustum& frustum)
{
    Merge(frustum.vertices_, NUM_FRUSTUM_VERTICES);
}

void BoundingBox::Merge(const Polyhedron& poly)
{
    for (unsigned i = 0; i < poly.faces_.size(); ++i)
    {
        const ea::vector<Vector3>& face = poly.faces_[i];
        if (!face.empty())
            Merge(&face[0], face.size());
    }
}

void BoundingBox::Merge(const Sphere& sphere)
{
    const Vector3& center = sphere.center_;
    float radius = sphere.radius_;

    Merge(center + Vector3(radius, radius, radius));
    Merge(center + Vector3(-radius, -radius, -radius));
}

void BoundingBox::Clip(const BoundingBox& box)
{
    if (box.min_.x_ > min_.x_)
        min_.x_ = box.min_.x_;
    if (box.max_.x_ < max_.x_)
        max_.x_ = box.max_.x_;
    if (box.min_.y_ > min_.y_)
        min_.y_ = box.min_.y_;
    if (box.max_.y_ < max_.y_)
        max_.y_ = box.max_.y_;
    if (box.min_.z_ > min_.z_)
        min_.z_ = box.min_.z_;
    if (box.max_.z_ < max_.z_)
        max_.z_ = box.max_.z_;

    if (min_.x_ > max_.x_ || min_.y_ > max_.y_ || min_.z_ > max_.z_)
    {
        min_ = Vector3(M_INFINITY, M_INFINITY, M_INFINITY);
        max_ = Vector3(-M_INFINITY, -M_INFINITY, -M_INFINITY);
    }
}

void BoundingBox::Transform(const Matrix3& transform)
{
    *this = Transformed(Matrix3x4(transform));
}

void BoundingBox::Transform(const Matrix3x4& transform)
{
    *this = Transformed(transform);
}

BoundingBox BoundingBox::Transformed(const Matrix3& transform) const
{
    return Transformed(Matrix3x4(transform));
}

BoundingBox BoundingBox::Transformed(const Matrix3x4& transform) const
{
#if URHO3D_SIMD
    using namespace Simd;
    const auto d = Float4Tag;
    const Float4 minPt = hn::LoadU(d, &min_.x_);
    const Float4 maxPt = hn::LoadU(d, &max_.x_);
    const Float4 center = hn::Mul(hn::Add(minPt, maxPt), hn::Set(d, 0.5f));
    const Float4 halfSize = hn::Sub(center, minPt);

    Float4 c0, c1, c2, c3;
    Transpose(hn::LoadU(d, &transform.m00_), hn::LoadU(d, &transform.m10_), hn::LoadU(d, &transform.m20_), hn::Zero(d),
        c0, c1, c2, c3);
    const Float4 newCenter =
        MulColumns(c0, c1, c2, c3, hn::Broadcast<0>(center), hn::Broadcast<1>(center), hn::Broadcast<2>(center));
    const Float4 newDir = MulColumns(hn::Abs(c0), hn::Abs(c1), hn::Abs(c2), hn::Zero(d),
        hn::Broadcast<0>(halfSize), hn::Broadcast<1>(halfSize), hn::Broadcast<2>(halfSize));

    BoundingBox ret;
    hn::StoreU(hn::Sub(newCenter, newDir), d, &ret.min_.x_);
    hn::StoreU(hn::Add(newCenter, newDir), d, &ret.max_.x_);
    return ret;
#else
    Vector3 newCenter = transform * Center();
    Vector3 oldEdge = Size() * 0.5f;
    Vector3 newEdge = Vector3(
        Abs(transform.m00_) * oldEdge.x_ + Abs(transform.m01_) * oldEdge.y_ + Abs(transform.m02_) * oldEdge.z_,
        Abs(transform.m10_) * oldEdge.x_ + Abs(transform.m11_) * oldEdge.y_ + Abs(transform.m12_) * oldEdge.z_,
        Abs(transform.m20_) * oldEdge.x_ + Abs(transform.m21_) * oldEdge.y_ + Abs(transform.m22_) * oldEdge.z_
    );

    return BoundingBox(newCenter - newEdge, newCenter + newEdge);
#endif
}

Rect BoundingBox::Projected(const Matrix4& projection) const
{
    Vector3 projMin = min_;
    Vector3 projMax = max_;
    if (projMin.z_ < M_MIN_NEARCLIP)
        projMin.z_ = M_MIN_NEARCLIP;
    if (projMax.z_ < M_MIN_NEARCLIP)
        projMax.z_ = M_MIN_NEARCLIP;

    Vector3 vertices[8];
    vertices[0] = projMin;
    vertices[1] = Vector3(projMax.x_, projMin.y_, projMin.z_);
    vertices[2] = Vector3(projMin.x_, projMax.y_, projMin.z_);
    vertices[3] = Vector3(projMax.x_, projMax.y_, projMin.z_);
    vertices[4] = Vector3(projMin.x_, projMin.y_, projMax.z_);
    vertices[5] = Vector3(projMax.x_, projMin.y_, projMax.z_);
    vertices[6] = Vector3(projMin.x_, projMax.y_, projMax.z_);
    vertices[7] = projMax;

    Rect rect;
    for (const auto& vertice : vertices)
    {
        Vector3 projected = projection * vertice;
        rect.Merge(Vector2(projected.x_, projected.y_));
    }

    return rect;
}

float BoundingBox::DistanceToPoint(const Vector3& point) const
{
    const Vector3 absOffset = VectorAbs(Center() - point);
    return VectorMax(Vector3::ZERO, absOffset - HalfSize()).Length();
}

float BoundingBox::SignedDistanceToPoint(const Vector3& point) const
{
    const Vector3 absOffset = VectorAbs(Center() - point);
    const Vector3 delta = absOffset - HalfSize();
    const float outerDistance = VectorMax(Vector3::ZERO, delta).Length();
    const float innerDistance = ea::max(delta.x_, ea::max(delta.y_, delta.z_));
    return innerDistance < 0 ? innerDistance : outerDistance;
}

float BoundingBox::DistanceToBoundingBox(const BoundingBox& box) const
{
    const Vector3 absOffset = VectorAbs(Center() - box.Center());
    const Vector3 maxHalfSize = VectorMax(HalfSize(), box.HalfSize());
    const Vector3 minHalfSize = VectorMin(HalfSize(), box.HalfSize());

    const Vector3 delta = absOffset - maxHalfSize - minHalfSize;
    return VectorMax(Vector3::ZERO, delta).Length();
}

float BoundingBox::SignedDistanceToBoundingBox(const BoundingBox& box) const
{
    const Vector3 absOffset = VectorAbs(Center() - box.Center());
    const Vector3 maxHalfSize = VectorMax(HalfSize(), box.HalfSize());
    const Vector3 minHalfSize = VectorMin(HalfSize(), box.HalfSize());

    const Vector3 outerDelta = absOffset - maxHalfSize - minHalfSize;
    const float outerDistance = VectorMax(Vector3::ZERO, outerDelta).Length();
    const Vector3 innerDelta = maxHalfSize - absOffset - minHalfSize;
    const float innerDistance = -ea::min(innerDelta.x_, ea::min(innerDelta.y_, innerDelta.z_));
    return innerDistance < 0 ? innerDistance : outerDistance;
}

Intersection BoundingBox::IsInside(const Sphere& sphere) const
{
    float distSquared = 0;
    float temp;
    const Vector3& center = sphere.center_;

    if (center.x_ < min_.x_)
    {
        temp = center.x_ - min_.x_;
        distSquared += temp * temp;
    }
    else if (center.x_ > max_.x_)
    {
        temp = center.x_ - max_.x_;
        distSquared += temp * temp;
    }
    if (center.y_ < min_.y_)
    {
        temp = center.y_ - min_.y_;
        distSquared += temp * temp;
    }
    else if (center.y_ > max_.y_)
    {
        temp = center.y_ - max_.y_;
        distSquared += temp * temp;
    }
    if (center.z_ < min_.z_)
    {
        temp = center.z_ - min_.z_;
        distSquared += temp * temp;
    }
    else if (center.z_ > max_.z_)
    {
        temp = center.z_ - max_.z_;
        distSquared += temp * temp;
    }

    float radius = sphere.radius_;
    if (distSquared > radius * radius)
        return OUTSIDE;
    else if (center.x_ - radius < min_.x_ || center.x_ + radius > max_.x_ || center.y_ - radius < min_.y_ ||
             center.y_ + radius > max_.y_ || center.z_ - radius < min_.z_ || center.z_ + radius > max_.z_)
        return INTERSECTS;
    else
        return INSIDE;
}

Intersection BoundingBox::IsInsideFast(const Sphere& sphere) const
{
    float distSquared = 0;
    float temp;
    const Vector3& center = sphere.center_;

    if (center.x_ < min_.x_)
    {
        temp = center.x_ - min_.x_;
        distSquared += temp * temp;
    }
    else if (center.x_ > max_.x_)
    {
        temp = center.x_ - max_.x_;
        distSquared += temp * temp;
    }
    if (center.y_ < min_.y_)
    {
        temp = center.y_ - min_.y_;
        distSquared += temp * temp;
    }
    else if (center.y_ > max_.y_)
    {
        temp = center.y_ - max_.y_;
        distSquared += temp * temp;
    }
    if (center.z_ < min_.z_)
    {
        temp = center.z_ - min_.z_;
        distSquared += temp * temp;
    }
    else if (center.z_ > max_.z_)
    {
        temp = center.z_ - max_.z_;
        distSquared += temp * temp;
    }

    float radius = sphere.radius_;
    if (distSquared >= radius * radius)
        return OUTSIDE;
    else
        return INSIDE;
}

ea::string BoundingBox::ToString() const
{
    return min_.ToString() + " - " + max_.ToString();
}

}

URHO3D_END_OPTIMIZED
