// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Physics/KinematicCharacterController.h>
#include <Urho3D/Physics/PhysicsWorld.h>
#include <Urho3D/Scene/Scene.h>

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
