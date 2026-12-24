// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Physics/RigidBody.h>
#include <Urho3D/Scene/Scene.h>

TEST_CASE("Rigid body keeps its values while it is not in a scene")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto body = MakeShared<RigidBody>(context);
    body->SetFriction(0.25f);
    body->SetLinearDamping(0.5f);
    body->SetAngularFactor(Vector3::UP);
    body->SetMass(1.0f);
    CHECK(body->GetFriction() == 0.25f);

    Node* node = scene->CreateChild("Body");
    node->AddComponent(body, 0);
    CHECK(body->GetFriction() == 0.25f);
    CHECK(body->GetLinearDamping() == 0.5f);
    CHECK(body->GetAngularFactor() == Vector3::UP);

    body->SetLinearVelocity(Vector3::FORWARD);
    node->RemoveComponent(body);
    CHECK(body->GetFriction() == 0.25f);
    CHECK(body->GetLinearVelocity() == Vector3::FORWARD);
}
