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

TEST_CASE("Failure event handlers can remove agents while the crowd is made")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    REQUIRE(Tests::CreateNavMesh<NavigationMesh>(scene)->Rebuild());
    auto* manager = scene->CreateComponent<CrowdManager>();

    // The first agent is not on the navigation mesh and fails
    Node* failedNode = scene->CreateChild("Failed");
    failedNode->SetPosition({100.0f, 0.0f, 0.0f});
    SharedPtr<CrowdAgent> failed{failedNode->CreateComponent<CrowdAgent>()};
    auto* agent = scene->CreateChild("Agent")->CreateComponent<CrowdAgent>();

    const int what = GENERATE(0, 1, 2);
    manager->SubscribeToEvent(manager, E_CROWD_AGENT_FAILURE, [&]
    {
        if (what == 0)
            failed->Remove();
        else if (what == 1)
            failed->SetEnabled(false);
        else
        {
            failed->Remove();
            failed = nullptr;
        }
    });

    manager->SetMaxAgents(10);
    CHECK(agent->IsInCrowd());
}

TEST_CASE("Event handlers can remove agents, the crowd and the navigation mesh during the crowd update")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto* mesh = Tests::CreateNavMesh<NavigationMesh>(scene);
    REQUIRE(mesh->Rebuild());

    auto* manager = scene->CreateComponent<CrowdManager>();
    ea::vector<SharedPtr<CrowdAgent>> agents;
    for (const float z : {-2.0f, 2.0f})
    {
        Node* node = scene->CreateChild("Agent");
        node->SetPosition({-5.0f, 0.0f, z});
        auto* agent = node->CreateComponent<CrowdAgent>();
        agent->SetMaxSpeed(2.0f);
        agent->SetMaxAccel(10.0f);
        agent->SetTargetPosition({5.0f, 0.0f, z});
        agents.emplace_back(agent);
    }

    const int what = GENERATE(0, 1, 2, 3);
    unsigned numEvents = 0;
    auto handler = MakeShared<Node>(context);
    handler->SubscribeToEvent(E_CROWD_AGENT_REPOSITION,
        [&]
    {
        if (++numEvents != 1)
            return;
        if (what == 0)
            agents[1]->GetNode()->Remove();
        else if (what == 1)
            agents[1]->Remove();
        else if (what == 2)
            manager->Remove();
        else
            mesh->GetNode()->Remove();
    });

    Tests::RunFrame(context, 0.5f, 0.1f);
    CHECK(numEvents > 0);
}

TEST_CASE("Disabled agents stay out of a new crowd")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    REQUIRE(Tests::CreateNavMesh<NavigationMesh>(scene)->Rebuild());
    auto* manager = scene->CreateComponent<CrowdManager>();
    auto* disabled = scene->CreateChild("Disabled")->CreateComponent<CrowdAgent>();
    auto* enabled = scene->CreateChild("Enabled")->CreateComponent<CrowdAgent>();
    disabled->SetEnabled(false);

    manager->SetMaxAgents(10);
    disabled->SetTargetPosition({1.0f, 0.0f, 1.0f});
    CHECK_FALSE(disabled->IsInCrowd());
    CHECK(enabled->IsInCrowd());
}

#endif
