// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/IO/VectorBuffer.h>
#include <Urho3D/Physics2D/CollisionBox2D.h>
#include <Urho3D/Physics2D/CollisionChain2D.h>
#include <Urho3D/Physics2D/CollisionCircle2D.h>
#include <Urho3D/Physics2D/CollisionPolygon2D.h>
#include <Urho3D/Physics2D/ConstraintDistance2D.h>
#include <Urho3D/Physics2D/ConstraintGear2D.h>
#include <Urho3D/Physics2D/ConstraintMotor2D.h>
#include <Urho3D/Physics2D/ConstraintPrismatic2D.h>
#include <Urho3D/Physics2D/ConstraintPulley2D.h>
#include <Urho3D/Physics2D/ConstraintRevolute2D.h>
#include <Urho3D/Physics2D/PhysicsEvents2D.h>
#include <Urho3D/Physics2D/PhysicsWorld2D.h>
#include <Urho3D/Physics2D/RigidBody2D.h>
#include <Urho3D/Scene/Scene.h>

using namespace Urho3D;

namespace
{

/// Create a node with a rigid body and a box of size 1x1.
RigidBody2D* CreateBox(Node* parent, const Vector2& position, BodyType2D type = BT_DYNAMIC)
{
    Node* node = parent->CreateChild();
    node->SetPosition2D(position);
    auto body = node->CreateComponent<RigidBody2D>();
    body->SetBodyType(type);
    auto shape = node->CreateComponent<CollisionBox2D>();
    shape->SetSize(Vector2::ONE);
    shape->SetDensity(1.0f);
    return body;
}

/// Save the scene and load it into a new scene.
SharedPtr<Scene> CloneScene(Context* context, Scene* scene)
{
    // XML omits default values, so the defaults are part of the test
    VectorBuffer buffer;
    REQUIRE(scene->SaveXML(buffer));
    buffer.Seek(0);
    auto result = MakeShared<Scene>(context);
    REQUIRE(result->LoadXML(buffer));
    return result;
}

}

TEST_CASE("Disabled and detached 2D shapes and joints stay inactive")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    RigidBody2D* body = CreateBox(scene, Vector2::ZERO);
    RigidBody2D* other = CreateBox(scene, Vector2(3.0f, 0.0f));

    auto shape = body->GetNode()->GetComponent<CollisionBox2D>();
    shape->SetEnabled(false);
    shape->SetSize(Vector2(2.0f, 2.0f));
    CHECK(!shape->GetFixture());

    auto joint = body->GetNode()->CreateComponent<ConstraintRevolute2D>();
    joint->SetEnabled(false);
    joint->SetOtherBody(other);
    CHECK(!joint->GetJoint());

    auto loaded = CloneScene(context, scene);
    Node* node = loaded->GetChildren()[0];
    CHECK(!node->GetComponent<CollisionBox2D>()->GetFixture());
    CHECK(!node->GetComponent<ConstraintRevolute2D>()->GetJoint());

    auto detached = MakeShared<CollisionBox2D>(context);
    detached->SetSize(Vector2(2.0f, 2.0f));
    CHECK(!detached->GetFixture());
}

TEST_CASE("Negative node scale mirrors 2D box and circle shapes")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* node = scene->CreateChild();
    node->CreateComponent<RigidBody2D>();
    auto box = node->CreateComponent<CollisionBox2D>();
    box->SetSize(Vector2::ONE);
    box->SetCenter(Vector2(1.0f, 2.0f));
    auto circle = node->CreateComponent<CollisionCircle2D>();
    circle->SetCenter(Vector2(1.0f, 2.0f));
    node->SetScale(Vector3(-1.0f, 1.0f, 1.0f));

    const auto circleShape = static_cast<const b2CircleShape*>(circle->GetFixture()->GetShape());
    CHECK(circleShape->m_radius == Catch::Approx(circle->GetRadius()));
    CHECK(circleShape->m_p.x == Catch::Approx(-1.0f));
    CHECK(circleShape->m_p.y == Catch::Approx(2.0f));

    // A point inside the box is inside only if the normals point outwards
    CHECK(box->GetFixture()->TestPoint(b2Vec2(-1.0f, 2.0f)));
}

TEST_CASE("2D shape saves zero filter bits")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto shape = CreateBox(scene, Vector2::ZERO)->GetNode()->GetComponent<CollisionBox2D>();
    shape->SetCategoryBits(0);
    shape->SetMaskBits(0);

    auto loaded = CloneScene(context, scene);
    auto shape2 = loaded->GetChildren()[0]->GetComponent<CollisionBox2D>();
    CHECK(shape2->GetCategoryBits() == 0);
    CHECK(shape2->GetMaskBits() == 0);
}

TEST_CASE("2D chain with too few vertices has no fixture")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* node = scene->CreateChild();
    node->CreateComponent<RigidBody2D>();
    auto chain = node->CreateComponent<CollisionChain2D>();

    chain->SetLoop(true);
    CHECK(!chain->GetFixture());
    chain->SetVertices({Vector2::ZERO, Vector2::RIGHT, Vector2::UP});
    CHECK(chain->GetFixture());
    chain->SetVerticesAttr({});
    CHECK(!chain->GetFixture());
}

TEST_CASE("Invalid 2D polygon has no fixture")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* node = scene->CreateChild();
    node->CreateComponent<RigidBody2D>();
    auto polygon = node->CreateComponent<CollisionPolygon2D>();
    CHECK(!polygon->GetFixture());

    polygon->SetVertices({Vector2::ZERO, Vector2::RIGHT, Vector2(2.0f, 0.0f)});
    CHECK(!polygon->GetFixture());

    ea::vector<Vector2> circle;
    for (int i = 0; i < 9; ++i)
        circle.push_back(Vector2(Cos(i * 40.0f), Sin(i * 40.0f)));
    polygon->SetVertices(circle);
    CHECK(!polygon->GetFixture());

    polygon->SetVertices({Vector2::ZERO, Vector2::RIGHT, Vector2::UP});
    CHECK(polygon->GetFixture());
}

TEST_CASE("2D shape follows a small scale change")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* node = scene->CreateChild();
    node->SetScale(0.01f);
    node->CreateComponent<RigidBody2D>();
    auto shape = node->CreateComponent<CollisionCircle2D>();
    shape->SetRadius(10.0f);

    node->SetScale(0.05f);
    CHECK(shape->GetFixture()->GetShape()->m_radius == Catch::Approx(0.5f));
}
