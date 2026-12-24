// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#if URHO3D_NAVIGATION && URHO3D_PHYSICS

#include "NavigationTestUtils.h"

#include <Urho3D/Navigation/CrowdAgent.h>
#include <Urho3D/Navigation/CrowdManager.h>
#include <Urho3D/Navigation/NavigationEvents.h>

TEST_CASE("A changed area count does not shift the next crowd filter")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    REQUIRE(Tests::CreateNavMesh<NavigationMesh>(scene)->Rebuild());
    auto* manager = scene->CreateComponent<CrowdManager>();

    const bool increase = GENERATE(true, false);
    const VariantVector before = increase
        ? VariantVector{2u, 1u, 2u, 0u, 3u, 4u, 0u}
        : VariantVector{2u, 1u, 2u, 1u, 5.0f, 3u, 4u, 0u};
    manager->SetAttribute("Filter Types", before);

    // Change only the area count of the first filter, as the inspector does
    VariantVector after = before;
    after[3] = increase ? 1u : 0u;
    manager->SetAttribute("Filter Types", after);

    CHECK(manager->GetNumAreas(0) == after[3].GetUInt());
    CHECK(manager->GetIncludeFlags(1) == 3);
    CHECK(manager->GetExcludeFlags(1) == 4);
}

TEST_CASE("Crowd filter types set before the crowd exists are applied")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto* manager = scene->CreateComponent<CrowdManager>();

    // One filter with two area costs
    const VariantVector filters{1u, 0xffffu, 0u, 2u, 1.0f, 5.0f};
    manager->SetAttribute("Filter Types", filters);
    CHECK(manager->GetAttribute("Filter Types").GetVariantVector().size() == filters.size());

    REQUIRE(Tests::CreateNavMesh<NavigationMesh>(scene)->Rebuild());
    CHECK(manager->GetNumAreas(0) == 2);
    CHECK(manager->GetAreaCost(0, 1) == 5.0f);
}

TEST_CASE("Agents which do not fit into a new crowd leave the crowd")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    REQUIRE(Tests::CreateNavMesh<NavigationMesh>(scene)->Rebuild());
    auto* manager = scene->CreateComponent<CrowdManager>();

    ea::vector<CrowdAgent*> agents;
    for (unsigned i = 0; i < 3; ++i)
        agents.push_back(scene->CreateChild("Agent")->CreateComponent<CrowdAgent>());

    manager->SetMaxAgents(1);
    CHECK(agents[0]->IsInCrowd());
    CHECK_FALSE(agents[1]->IsInCrowd());
    CHECK_FALSE(agents[2]->IsInCrowd());
}

TEST_CASE("The crowd does not use a cleared navigation mesh")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto* mesh = Tests::CreateNavMesh<NavigationMesh>(scene);
    REQUIRE(mesh->Rebuild());
    const ea::vector<unsigned char> data = mesh->GetAttribute("Navigation Data").GetBuffer();
    auto* manager = scene->CreateComponent<CrowdManager>();
    manager->SetAreaCost(0, 1, 5.0f);
    auto* agent = scene->CreateChild("Agent")->CreateComponent<CrowdAgent>();
    agent->SetMaxSpeed(1.0f);

    mesh->Clear();
    CHECK_FALSE(agent->IsInCrowd());
    agent->SetTargetPosition({5.0f, 0.0f, 0.0f});
    Tests::RunFrame(context, 0.2f, 0.1f);

    mesh->SetAttribute("Navigation Data", data);
    CHECK(agent->IsInCrowd());
    CHECK(manager->GetAreaCost(0, 1) == 5.0f);
    Tests::RunFrame(context, 0.2f, 0.1f);
}

TEST_CASE("The formation handler can remove an agent which stays alive")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    REQUIRE(Tests::CreateNavMesh<NavigationMesh>(scene)->Rebuild());
    auto* manager = scene->CreateComponent<CrowdManager>();
    const SharedPtr<CrowdAgent> agent{scene->CreateChild("Agent")->CreateComponent<CrowdAgent>()};
    manager->SubscribeToEvent(manager, E_CROWD_AGENT_FORMATION, [&] { agent->Remove(); });

    manager->SetCrowdTarget({1.0f, 0.0f, 1.0f});
    CHECK_FALSE(agent->IsInCrowd());
}

TEST_CASE("The formation event reaches the agent node")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    REQUIRE(Tests::CreateNavMesh<NavigationMesh>(scene)->Rebuild());
    auto* manager = scene->CreateComponent<CrowdManager>();
    Node* node = scene->CreateChild("Agent");
    auto* agent = node->CreateComponent<CrowdAgent>();
    node->SubscribeToEvent(node, E_CROWD_AGENT_NODE_FORMATION,
        [](VariantMap& eventData) { eventData[CrowdAgentFormation::P_POSITION] = Vector3{2.0f, 0.0f, 2.0f}; });

    manager->SetCrowdTarget({1.0f, 0.0f, 1.0f});
    CHECK(agent->GetTargetPosition() == Vector3{2.0f, 0.0f, 2.0f});
}

#endif
