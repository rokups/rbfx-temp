// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#if URHO3D_NAVIGATION && URHO3D_PHYSICS

#include "NavigationTestUtils.h"

#include <Urho3D/Navigation/CrowdAgent.h>
#include <Urho3D/Navigation/CrowdManager.h>
#include <Urho3D/Navigation/NavigationEvents.h>

TEST_CASE("Crowd agents move in world space with a transformed navigation mesh node")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto* mesh = Tests::CreateNavMesh<NavigationMesh>(scene);

    const float scale = GENERATE(1.0f, 2.0f);
    mesh->GetNode()->SetTransform({100.0f, 0.0f, -50.0f}, Quaternion(90.0f, Vector3::UP), scale);
    const Matrix3x4 transform = mesh->GetNode()->GetWorldTransform();
    REQUIRE(mesh->Rebuild());

    scene->CreateComponent<CrowdManager>();
    Node* node = scene->CreateChild("Agent");
    node->SetWorldPosition(transform * Vector3(-5.0f, 0.0f, 0.0f));
    auto* agent = node->CreateComponent<CrowdAgent>();
    agent->SetMaxSpeed(2.0f * scale);
    agent->SetMaxAccel(10.0f * scale);

    REQUIRE(agent->IsInCrowd());
    CHECK(agent->GetPosition().DistanceToPoint(node->GetWorldPosition()) < 0.5f * scale);

    const Vector3 target = transform * Vector3(5.0f, 0.0f, 0.0f);
    agent->SetTargetPosition(target);
    Tests::RunFrame(context, 1.0f, 1.0f / 30.0f);

    const Vector3 direction = (target - transform * Vector3(-5.0f, 0.0f, 0.0f)).Normalized();
    CHECK(agent->GetActualVelocity().DotProduct(direction) == Catch::Approx(2.0f * scale).epsilon(0.05));
    CHECK(node->GetWorldPosition().DistanceToPoint(agent->GetPosition()) < 0.01f);

    Tests::RunFrame(context, 7.0f, 1.0f / 30.0f);
    CHECK((node->GetWorldPosition() - target).ToXZ().Length() < 0.3f * scale);

    agent->SetTargetVelocity(-direction * scale);
    Tests::RunFrame(context, 1.0f, 1.0f / 30.0f);
    CHECK(agent->GetActualVelocity().DotProduct(-direction) == Catch::Approx(scale).epsilon(0.05));

    // Move the node from outside. A node notifies the agent only when its world transform is up to date
    node->GetWorldTransform();
    node->SetWorldPosition(transform * Vector3(0.0f, 0.0f, 5.0f));
    CHECK(agent->GetPosition().DistanceToPoint(node->GetWorldPosition()) < 0.01f);
}

#endif
