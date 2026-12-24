// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Physics/CollisionShape.h>
#include <Urho3D/Physics/KinematicCharacterController.h>
#include <Urho3D/Physics/PhysicsEvents.h>
#include <Urho3D/Physics/PhysicsWorld.h>
#include <Urho3D/Physics/RigidBody.h>
#include <Urho3D/Scene/Scene.h>

#include <Bullet/BulletDynamics/Dynamics/btDiscreteDynamicsWorld.h>

TEST_CASE("Kinematic controller that was never enabled accepts settings")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* node = scene->CreateChild("Character");
    node->SetEnabled(false);
    auto controller = node->CreateComponent<KinematicCharacterController>();

    controller->SetGravity({0.0f, -1.0f, 0.0f});
    controller->SetStepHeight(0.1f);
    controller->SetMaxSlope(10.0f);
    controller->Jump();
    controller->SetWalkIncrement(Vector3::FORWARD);
    controller->ApplyAttributes();

    CHECK_FALSE(controller->OnGround());
    CHECK_FALSE(controller->CanJump());
    CHECK(controller->GetLinearVelocity() == Vector3::ZERO);

    node->SetEnabled(true);
    CHECK(controller->GetGravity() == Vector3{0.0f, -1.0f, 0.0f});
}

TEST_CASE("Layer setters keep a disabled character out of the world")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto world = scene->CreateComponent<PhysicsWorld>();
    Node* node = scene->CreateChild("Character");
    auto controller = node->CreateComponent<KinematicCharacterController>();

    node->SetEnabled(false);
    const int numObjects = world->GetWorld()->getNumCollisionObjects();

    controller->SetCollisionLayer(2);
    controller->SetCollisionMask(4);
    controller->SetCollisionLayerAndMask(8, 16);
    CHECK(world->GetWorld()->getNumCollisionObjects() == numObjects);
    controller->ApplyAttributes();

    CHECK(world->GetWorld()->getNumCollisionObjects() == numObjects);
}

TEST_CASE("Kinematic controller sends trigger events with the world and ends them on disable")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto world = scene->CreateComponent<PhysicsWorld>();

    Node* triggerNode = scene->CreateChild("Trigger");
    triggerNode->CreateComponent<RigidBody>()->SetTrigger(true);
    triggerNode->CreateComponent<CollisionShape>()->SetBox(Vector3::ONE * 10.0f);

    Node* node = scene->CreateChild("Character");
    auto controller = node->CreateComponent<KinematicCharacterController>();
    controller->SetGravity(Vector3::ZERO);

    unsigned numStarted = 0;
    unsigned numEnded = 0;
    const auto listener = MakeShared<Node>(context);
    listener->SubscribeToEvent(controller, E_PHYSICSCOLLISIONSTART, [&](VariantMap& eventData)
    {
        CHECK(eventData[PhysicsCollision::P_WORLD].GetPtr() == world);
        ++numStarted;
    });
    listener->SubscribeToEvent(controller, E_PHYSICSCOLLISIONEND, [&](VariantMap& eventData)
    {
        CHECK(eventData[PhysicsCollision::P_WORLD].GetPtr() == world);
        ++numEnded;
    });

    for (unsigned i = 0; i < 5; ++i)
        scene->Update(1.0f / 60.0f);
    REQUIRE(numStarted == 1);

    node->SetEnabled(false);
    CHECK(numEnded == 1);
}

TEST_CASE("Trigger removed by its start handler does not end the other triggers")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const bool zoneFirst = GENERATE(false, true);
    auto scene = MakeShared<Scene>(context);
    scene->CreateComponent<PhysicsWorld>();

    const auto createTrigger = [&](const char* name)
    {
        Node* node = scene->CreateChild(name);
        node->CreateComponent<RigidBody>()->SetTrigger(true);
        node->CreateComponent<CollisionShape>()->SetBox(Vector3::ONE * 10.0f);
        return node;
    };
    WeakPtr<Node> zone;
    if (zoneFirst)
        zone = createTrigger("Zone");
    WeakPtr<Node> pickup{createTrigger("Pickup")};
    if (!zoneFirst)
        zone = createTrigger("Zone");

    Node* node = scene->CreateChild("Character");
    auto controller = node->CreateComponent<KinematicCharacterController>();
    controller->SetGravity(Vector3::ZERO);

    unsigned numStarted = 0;
    unsigned numEnded = 0;
    const auto listener = MakeShared<Node>(context);
    listener->SubscribeToEvent(pickup, E_NODECOLLISIONSTART, [&](VariantMap&) { pickup->Remove(); });
    listener->SubscribeToEvent(zone, E_NODECOLLISIONSTART, [&](VariantMap&) { ++numStarted; });
    listener->SubscribeToEvent(zone, E_NODECOLLISIONEND, [&](VariantMap&) { ++numEnded; });

    for (unsigned i = 0; i < 5; ++i)
        scene->Update(1.0f / 60.0f);
    CHECK_FALSE(pickup);
    CHECK(numStarted == 1);
    CHECK(numEnded == 0);
}
