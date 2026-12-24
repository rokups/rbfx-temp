// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/IO/VectorBuffer.h>
#include <Urho3D/Physics2D/CollisionBox2D.h>
#include <Urho3D/Physics2D/ConstraintPulley2D.h>
#include <Urho3D/Physics2D/PhysicsEvents2D.h>
#include <Urho3D/Physics2D/PhysicsWorld2D.h>
#include <Urho3D/Physics2D/RigidBody2D.h>
#include <Urho3D/Scene/Scene.h>
#include <Urho3D/Scene/SceneEvents.h>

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

}

TEST_CASE("2D physics world saves the disabled flags")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto world = scene->CreateComponent<PhysicsWorld2D>();
    CHECK(world->GetAllowSleeping());
    world->SetDrawShape(false);
    world->SetAllowSleeping(false);
    world->SetWarmStarting(false);
    world->SetAutoClearForces(false);

    VectorBuffer buffer;
    REQUIRE(scene->SaveXML(buffer));
    buffer.Seek(0);
    auto loaded = MakeShared<Scene>(context);
    REQUIRE(loaded->LoadXML(buffer));

    auto world2 = loaded->GetComponent<PhysicsWorld2D>();
    CHECK(!world2->GetDrawShape());
    CHECK(!world2->GetAllowSleeping());
    CHECK(!world2->GetWarmStarting());
    CHECK(!world2->GetAutoClearForces());
}

TEST_CASE("2D queries filter by the category of a fixture")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    RigidBody2D* body = CreateBox(scene, Vector2::ZERO);
    body->GetNode()->GetComponent<CollisionBox2D>()->SetCategoryBits(4);
    auto world = scene->GetComponent<PhysicsWorld2D>();

    CHECK(world->GetRigidBody(Vector2::ZERO, 4) == body);
    CHECK(world->GetRigidBody(Vector2::ZERO, 2) == nullptr);

    PhysicsRaycastResult2D result;
    world->RaycastSingle(result, Vector2(-2.0f, 0.0f), Vector2(2.0f, 0.0f), 2);
    CHECK(result.body_ == nullptr);
    ea::vector<PhysicsRaycastResult2D> results;
    world->Raycast(results, Vector2(-2.0f, 0.0f), Vector2(2.0f, 0.0f), 4);
    CHECK(results.size() == 1);
}

TEST_CASE("2D AABB query returns each body once")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    RigidBody2D* body = CreateBox(scene, Vector2::ZERO);
    body->GetNode()->CreateComponent<CollisionBox2D>();
    auto world = scene->GetComponent<PhysicsWorld2D>();

    ea::vector<RigidBody2D*> results{nullptr};
    world->GetRigidBodies(results, Rect(-Vector2::ONE, Vector2::ONE));
    CHECK(results == ea::vector<RigidBody2D*>{body});
}
