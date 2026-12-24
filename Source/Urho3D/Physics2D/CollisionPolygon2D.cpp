// Copyright (c) 2008-2022 the Urho3D project.
// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "Urho3D/Precompiled.h"

#include "Urho3D/Core/Context.h"
#include "Urho3D/IO/Log.h"
#include "Urho3D/IO/MemoryBuffer.h"
#include "Urho3D/IO/VectorBuffer.h"
#include "Urho3D/Physics2D/CollisionPolygon2D.h"
#include "Urho3D/Physics2D/PhysicsUtils2D.h"

#include "Urho3D/DebugNew.h"

namespace Urho3D
{

CollisionPolygon2D::CollisionPolygon2D(Context* context) :
    CollisionShape2D(context)
{
    fixtureDef_.shape = &polygonShape_;
}

CollisionPolygon2D::~CollisionPolygon2D() = default;

void CollisionPolygon2D::RegisterObject(Context* context)
{
    context->AddFactoryReflection<CollisionPolygon2D>(Category_Physics2D);

    URHO3D_ACCESSOR_ATTRIBUTE("Is Enabled", IsEnabled, SetEnabled, bool, true, AM_DEFAULT);
    URHO3D_COPY_BASE_ATTRIBUTES(CollisionShape2D);
    URHO3D_MIXED_ACCESSOR_ATTRIBUTE("Vertices", GetVerticesAttr, SetVerticesAttr, ea::vector<unsigned char>, Variant::emptyBuffer, AM_DEFAULT);
}

void CollisionPolygon2D::SetVertexCount(unsigned count)
{
    vertices_.resize(count);
}

void CollisionPolygon2D::SetVertex(unsigned index, const Vector2& vertex)
{
    if (index >= vertices_.size())
        return;

    vertices_[index] = vertex;

    if (index == vertices_.size() - 1)
    {
        RecreateFixture();
    }
}

void CollisionPolygon2D::SetVertices(const ea::vector<Vector2>& vertices)
{
    vertices_ = vertices;

    RecreateFixture();
}

void CollisionPolygon2D::SetVerticesAttr(const ea::vector<unsigned char>& value)
{
    if (value.empty())
        return;

    ea::vector<Vector2> vertices;

    MemoryBuffer buffer(value);
    while (!buffer.IsEof())
        vertices.push_back(buffer.ReadVector2());

    SetVertices(vertices);
}

ea::vector<unsigned char> CollisionPolygon2D::GetVerticesAttr() const
{
    VectorBuffer ret;

    for (unsigned i = 0; i < vertices_.size(); ++i)
        ret.WriteVector2(vertices_[i]);

    return ret.GetBuffer();
}

void CollisionPolygon2D::ApplyNodeWorldScale()
{
    RecreateFixture();
}

void CollisionPolygon2D::RecreateFixture()
{
    ReleaseFixture();

    // CreateFixture skips an empty polygon
    polygonShape_.m_count = 0;

    if (vertices_.size() < 3)
        return;

    if (vertices_.size() > b2_maxPolygonVertices)
    {
        URHO3D_LOGERROR("CollisionPolygon2D supports at most {} vertices, got {}", b2_maxPolygonVertices, vertices_.size());
        return;
    }

    ea::vector<b2Vec2> b2Vertices;
    unsigned count = vertices_.size();
    b2Vertices.resize(count);

    Vector2 worldScale(cachedWorldScale_.x_, cachedWorldScale_.y_);
    for (unsigned i = 0; i < count; ++i)
        b2Vertices[i] = ToB2Vec2(vertices_[i] * worldScale);

    // Box2D asserts on a polygon without area
    b2Vec2 farthest = b2Vertices[0];
    for (const b2Vec2& vertex : b2Vertices)
    {
        if (b2DistanceSquared(vertex, b2Vertices[0]) > b2DistanceSquared(farthest, b2Vertices[0]))
            farthest = vertex;
    }
    const b2Vec2 axis = farthest - b2Vertices[0];
    float maxCross = 0.0f;
    for (const b2Vec2& vertex : b2Vertices)
        maxCross = Max(maxCross, Abs(b2Cross(axis, vertex - b2Vertices[0])));
    if (maxCross <= b2_linearSlop * axis.Length())
    {
        URHO3D_LOGERROR("CollisionPolygon2D vertices are on one line");
        return;
    }

    polygonShape_.Set(&b2Vertices[0], count);
    if (static_cast<unsigned>(polygonShape_.m_count) < count)
        URHO3D_LOGWARNING("CollisionPolygon2D uses the convex hull, which has {} of {} vertices", polygonShape_.m_count, count);

    CreateFixture();
}

}
