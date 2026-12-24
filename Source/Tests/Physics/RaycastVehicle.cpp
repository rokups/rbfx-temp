// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Physics/CollisionShape.h>
#include <Urho3D/Physics/PhysicsWorld.h>
#include <Urho3D/Physics/RaycastVehicle.h>
#include <Urho3D/Physics/RigidBody.h>
#include <Urho3D/Resource/XMLFile.h>
#include <Urho3D/Scene/Scene.h>

#include <Bullet/BulletDynamics/Dynamics/btDiscreteDynamicsWorld.h>

namespace
{

RaycastVehicle* CreateVehicle(Scene* scene)
{
    Node* node = scene->CreateChild("Vehicle");
    node->SetPosition({0.0f, 2.0f, 0.0f});
    node->CreateComponent<RigidBody>()->SetMass(100.0f);
    node->CreateComponent<CollisionShape>()->SetBox(Vector3::ONE);
    return node->CreateComponent<RaycastVehicle>();
}

RaycastVehicleWheel* AddWheel(RaycastVehicle* vehicle)
{
    // The wheel adds itself to the vehicle of a parent node
    return vehicle->GetNode()->CreateChild("Wheel")->CreateComponent<RaycastVehicleWheel>();
}

void Step(Scene* scene, unsigned count)
{
    for (unsigned i = 0; i < count; ++i)
        scene->Update(1.0f / 60.0f);
}

} // namespace

TEST_CASE("Raycast vehicle survives the removal of its body")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    RaycastVehicle* vehicle = CreateVehicle(scene);
    vehicle->Init();
    AddWheel(vehicle);
    Step(scene, 3);
    REQUIRE(vehicle->GetNumWheels() == 1);

    vehicle->GetNode()->RemoveComponent<RigidBody>();
    Step(scene, 3);
    CHECK(vehicle->GetNumWheels() == 0);
}

TEST_CASE("Raycast vehicle accepts calls before Init")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    RaycastVehicle* vehicle = CreateVehicle(scene);
    RaycastVehicleWheel* wheel = AddWheel(vehicle);

    Step(scene, 3);
    vehicle->ResetSuspension();
    vehicle->ResetWheels();
    vehicle->UpdateWheelTransform(0, true);
    CHECK(vehicle->GetWheelPosition(0) == Vector3::ZERO);
    CHECK(vehicle->GetWheelRotation(0) == Quaternion::IDENTITY);
    CHECK(vehicle->GetWheelConnectionPoint(0) == Vector3::ZERO);
    vehicle->RemoveWheel(wheel);
    CHECK_FALSE(vehicle->GetWheel(0));
}

TEST_CASE("Wheel connection point survives a save and a load")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto wheel = scene->CreateChild("Wheel")->CreateComponent<RaycastVehicleWheel>();
    wheel->SetConnectionPoint(Vector3::DOWN);

    XMLFile file(context);
    XMLElement root = file.CreateRoot("component");
    REQUIRE(wheel->SaveXML(root));
    auto copy = scene->CreateChild("Copy")->CreateComponent<RaycastVehicleWheel>();
    REQUIRE(copy->LoadXML(root));
    CHECK(copy->GetConnectionPoint() == Vector3::DOWN);
}
