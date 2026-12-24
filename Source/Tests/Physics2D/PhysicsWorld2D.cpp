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

namespace
{

/// Record the contact events of a node.
struct ContactLog
{
    ContactLog(Scene* scene, Node* node)
    {
        scene->SubscribeToEvent(node, E_NODEBEGINCONTACT2D, [this](VariantMap&) { events_ += "B"; });
        scene->SubscribeToEvent(node, E_NODEENDCONTACT2D, [this](VariantMap&) { events_ += "E"; });
    }

    ea::string events_;
};

}

TEST_CASE("2D contacts send begin and end events")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    CreateBox(scene, Vector2::ZERO, BT_STATIC);
    RigidBody2D* body = CreateBox(scene, Vector2(0.0f, 0.9f));
    ContactLog log(scene, body->GetNode());

    scene->Update(1.0f / 60.0f);
    CHECK(log.events_ == "B");

    body->GetNode()->SetPosition2D(Vector2(0.0f, 5.0f));
    scene->Update(1.0f / 60.0f);
    CHECK(log.events_ == "BE");
}

TEST_CASE("Removed or disabled 2D bodies and shapes send end events")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    RigidBody2D* ground = CreateBox(scene, Vector2::ZERO, BT_STATIC);
    RigidBody2D* body = CreateBox(scene, Vector2(0.0f, 0.9f));
    ContactLog log(scene, body->GetNode());
    scene->Update(1.0f / 60.0f);
    REQUIRE(log.events_ == "B");

    SECTION("disabled body")
    {
        ground->SetEnabled(false);
        scene->Update(1.0f / 60.0f);
        CHECK(log.events_ == "BE");
        ground->SetEnabled(true);
        // Box2D finds the contact of an activated body at the end of a step
        scene->Update(1.0f / 60.0f);
        scene->Update(1.0f / 60.0f);
        CHECK(log.events_ == "BEB");
    }
    SECTION("removed node")
    {
        ground->GetNode()->Remove();
        scene->Update(1.0f / 60.0f);
        CHECK(log.events_ == "BE");
    }
    SECTION("removed shape")
    {
        ground->GetNode()->GetComponent<CollisionBox2D>()->Remove();
        scene->Update(1.0f / 60.0f);
        CHECK(log.events_ == "BE");
    }
}

TEST_CASE("2D contact handler can remove and disable during the step")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    RigidBody2D* ground = CreateBox(scene, Vector2::ZERO, BT_STATIC);
    RigidBody2D* body = CreateBox(scene, Vector2(0.0f, 0.9f));
    WeakPtr<Node> groundNode(ground->GetNode());
    ContactLog log(scene, body->GetNode());

    int mode = 0;
    scene->SubscribeToEvent(body->GetNode(), E_NODEUPDATECONTACT2D, [&](VariantMap&)
    {
        if (!groundNode)
            return;
        if (mode == 0)
            groundNode->Remove();
        else if (mode == 1)
            groundNode->GetComponent<CollisionBox2D>()->Remove();
        else
            groundNode->SetEnabled(false);
    });
    for (int i : {0, 1, 2})
    {
        DYNAMIC_SECTION("mode " << i)
        {
            mode = i;
            scene->Update(1.0f / 60.0f);
            scene->Update(1.0f / 60.0f);
            CHECK(log.events_ == "BE");
        }
    }
}

TEST_CASE("2D single raycast returns the nearest hit and no old data")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    RigidBody2D* farBody = CreateBox(scene, Vector2(4.0f, 0.0f));
    RigidBody2D* nearBody = CreateBox(scene, Vector2::ZERO);
    auto world = scene->GetComponent<PhysicsWorld2D>();

    PhysicsRaycastResult2D result;
    world->RaycastSingle(result, Vector2(-2.0f, 0.0f), Vector2(6.0f, 0.0f));
    CHECK(result.body_ == nearBody);
    CHECK(result.distance_ == Catch::Approx(1.5f).margin(0.05f));
    CHECK(farBody != nearBody);

    world->RaycastSingle(result, Vector2(-2.0f, 5.0f), Vector2(6.0f, 5.0f));
    CHECK(!(result != PhysicsRaycastResult2D{}));
}

TEST_CASE("2D screen query without a renderer returns null")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto world = MakeShared<PhysicsWorld2D>(context);
    CHECK(world->GetRigidBody(0, 0) == nullptr);
}

TEST_CASE("2D pre-solve event reaches a global and a world receiver")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    CreateBox(scene, Vector2::ZERO, BT_STATIC);
    RigidBody2D* body = CreateBox(scene, Vector2(0.0f, 0.9f));
    auto world = scene->GetComponent<PhysicsWorld2D>();

    int events = 0;
    SECTION("global receiver")
    {
        scene->SubscribeToEvent(E_PHYSICSUPDATECONTACT2D, [&](VariantMap&) { ++events; });
    }
    SECTION("world receiver")
    {
        scene->SubscribeToEvent(world, E_PHYSICSUPDATECONTACT2D, [&](VariantMap&) { ++events; });
    }
    scene->Update(1.0f / 60.0f);
    CHECK(events > 0);
    scene->UnsubscribeFromEvent(E_PHYSICSUPDATECONTACT2D);
}
