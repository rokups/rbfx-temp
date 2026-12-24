// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#if URHO3D_NAVIGATION && URHO3D_PHYSICS

#include "NavigationTestUtils.h"

#include <Urho3D/Navigation/DynamicNavigationMesh.h>
#include <Urho3D/Navigation/Obstacle.h>

TEST_CASE("Obstacle added before the navigation mesh follows the mesh")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* meshNode = scene->CreateChild("Mesh");
    Node* obstacleNode = meshNode->CreateChild("Obstacle");
    obstacleNode->CreateComponent<Obstacle>()->SetRadius(2.0f);

    meshNode->CreateComponent<Navigable>();
    auto* mesh = meshNode->CreateComponent<DynamicNavigationMesh>();
    mesh->SetTileSize(32);
    mesh->SetCellSize(0.2f);
    mesh->SetPadding({0.0f, 4.0f, 0.0f});
    Tests::CreateNavBox(meshNode, {0.0f, -0.1f, 0.0f}, {20.0f, 0.2f, 20.0f});
    REQUIRE(mesh->Rebuild());
    Tests::RunFrame(context, 0.1f);
    CHECK_FALSE(Tests::IsWalkable(mesh, Vector3::ZERO));

    obstacleNode->Remove();
    Tests::RunFrame(context, 0.1f);
    CHECK(Tests::IsWalkable(mesh, Vector3::ZERO));

    // A disabled obstacle is connected by a rebuild and by an allocation, and cuts the mesh when enabled
    auto* disabled = meshNode->CreateChild("Disabled")->CreateComponent<Obstacle>();
    disabled->SetRadius(2.0f);
    disabled->SetEnabled(false);
    Node* lateNode = scene->CreateChild("Late");
    auto* late = lateNode->CreateComponent<Obstacle>();
    late->SetRadius(2.0f);
    late->SetEnabled(false);

    if (GENERATE(false, true))
    {
        REQUIRE(mesh->Allocate());
        REQUIRE(mesh->BuildTiles({-2, -2}, {1, 1}));
    }
    else
        REQUIRE(mesh->Rebuild());

    late->SetEnabled(true);
    Tests::RunFrame(context, 0.1f);
    CHECK_FALSE(Tests::IsWalkable(mesh, Vector3::ZERO));
}

TEST_CASE("Obstacles of a streamed mesh come in with their tiles")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    // Far obstacles must not use the only slot
    for (int i = 0; i < 4; ++i)
    {
        Node* farNode = scene->CreateChild("Far");
        farNode->SetPosition({100.0f + i, 0.0f, 100.0f});
        farNode->CreateComponent<Obstacle>()->SetRadius(2.0f);
    }
    scene->CreateChild("Near")->CreateComponent<Obstacle>()->SetRadius(2.0f);

    auto* mesh = Tests::CreateNavMesh<DynamicNavigationMesh>(scene);
    mesh->SetMaxObstacles(1);
    REQUIRE(mesh->Allocate());
    REQUIRE(mesh->BuildTiles({-2, -2}, {1, 1}));
    Tests::RunFrame(context, 0.1f);
    CHECK_FALSE(Tests::IsWalkable(mesh, Vector3::ZERO));
}

TEST_CASE("A queued obstacle can be removed from the scene")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto* mesh = Tests::CreateNavMesh<DynamicNavigationMesh>(scene);
    REQUIRE(mesh->Rebuild());

    Node* obstacleNode = mesh->GetNode()->CreateChild("Obstacle");
    SharedPtr<Obstacle> obstacle{obstacleNode->CreateComponent<Obstacle>()};
    obstacle->Remove();
    Tests::RunFrame(context, 0.1f);
    CHECK(Tests::IsWalkable(mesh, Vector3::ZERO));
}

TEST_CASE("Obstacles stay after a load of navigation data")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto* mesh = Tests::CreateNavMesh<DynamicNavigationMesh>(scene);
    REQUIRE(mesh->Rebuild());
    Node* first = mesh->GetNode()->CreateChild("First");
    first->SetPosition({-4.0f, 0.0f, 0.0f});
    first->CreateComponent<Obstacle>()->SetRadius(2.0f);
    Node* second = mesh->GetNode()->CreateChild("Second");
    second->SetPosition({4.0f, 0.0f, 0.0f});
    second->CreateComponent<Obstacle>()->SetRadius(2.0f);
    Tests::RunFrame(context, 0.1f);

    const Variant data = mesh->GetAttribute("Navigation Data");
    mesh->SetAttribute("Navigation Data", data);
    Tests::RunFrame(context, 0.1f);
    CHECK_FALSE(Tests::IsWalkable(mesh, {-4.0f, 0.0f, 0.0f}));
    CHECK_FALSE(Tests::IsWalkable(mesh, {4.0f, 0.0f, 0.0f}));

    second->Remove();
    Tests::RunFrame(context, 0.1f);
    CHECK_FALSE(Tests::IsWalkable(mesh, {-4.0f, 0.0f, 0.0f}));
    CHECK(Tests::IsWalkable(mesh, {4.0f, 0.0f, 0.0f}));
}

#endif
