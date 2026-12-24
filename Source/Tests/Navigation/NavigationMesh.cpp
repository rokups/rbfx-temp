// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#if URHO3D_NAVIGATION && URHO3D_PHYSICS

#include "NavigationTestUtils.h"

#include <Urho3D/Navigation/DynamicNavigationMesh.h>
#include <Urho3D/Navigation/NavArea.h>
#include <Urho3D/Navigation/Obstacle.h>
#include <Urho3D/Navigation/CrowdManager.h>
#include <Urho3D/Core/WorkQueue.h>
#include <Urho3D/Navigation/NavigationEvents.h>
#include <Urho3D/Scene/SceneEvents.h>

TEST_CASE("Obstacles, nav areas and tiles follow the transform of the navigation mesh node")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto* mesh = Tests::CreateNavMesh<DynamicNavigationMesh>(scene);
    Node* meshNode = mesh->GetNode();

    const float scale = GENERATE(1.0f, 2.0f);
    meshNode->SetTransform({100.0f, 0.0f, -50.0f}, Quaternion(90.0f, Vector3::UP), scale);
    const Matrix3x4 transform = meshNode->GetWorldTransform();

    Node* areaNode = meshNode->CreateChild("Area");
    areaNode->SetPosition({5.0f, 0.0f, 5.0f});
    auto* area = areaNode->CreateComponent<NavArea>();
    area->SetBoundingBox({Vector3(-2.0f, -1.0f, -2.0f) * scale, Vector3(2.0f, 1.0f, 2.0f) * scale});
    area->SetAreaID(3);

    REQUIRE(mesh->Rebuild());

    Node* obstacleNode = meshNode->CreateChild("Obstacle");
    auto* obstacle = obstacleNode->CreateComponent<Obstacle>();
    obstacle->SetRadius(2.0f * scale);
    obstacle->SetHeight(2.0f * scale);
    Tests::RunFrame(context, 0.1f);

    ea::vector<Vector3> path;
    mesh->FindPath(path, transform * Vector3(-6.0f, 0.0f, 0.0f), transform * Vector3(6.0f, 0.0f, 0.0f));
    REQUIRE(path.size() > 2);
    CHECK(Tests::GetPathLength(path) > 12.5f * scale);

    const Vector3 center = transform * Vector3::ZERO;
    CHECK((mesh->FindNearestPoint(center, {4.0f, 1.0f, 4.0f}) - center).ToXZ().Length() > 1.5f * scale);

    ea::vector<NavigationPathPoint> points;
    mesh->FindPath(points, transform * Vector3(5.0f, 0.0f, 5.0f), transform * Vector3(5.5f, 0.0f, 5.0f));
    REQUIRE(!points.empty());
    CHECK(points.front().areaID_ == 3);

    CHECK(mesh->GetTileIndex(transform * Vector3(1.0f, 0.0f, 7.0f)) == IntVector2(0, 1));
    CHECK(mesh->IsObstacleInTile(obstacle, {0, 0}));
    CHECK_FALSE(mesh->IsObstacleInTile(obstacle, {1, 1}));
}

TEMPLATE_TEST_CASE("A rebuild removes tiles which lost all geometry", "", NavigationMesh, DynamicNavigationMesh)
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto* mesh = Tests::CreateNavMesh<TestType>(scene);
    REQUIRE(mesh->Rebuild());
    REQUIRE(mesh->HasTile({0, 0}));

    mesh->GetNode()->GetChild("Box")->Remove();
    const bool async = GENERATE(false, true);
    if (async)
    {
        mesh->BuildTilesAsync({0, 0}, {0, 0}, nullptr, [](const IntVector2&, bool) {});
        context->GetSubsystem<WorkQueue>()->CompleteAll();
    }
    else
        mesh->BuildTiles({0, 0}, {0, 0});

    CHECK_FALSE(mesh->HasTile({0, 0}));
    CHECK(mesh->HasTile({-1, 0}));
}

TEST_CASE("Async tile build works without a callback")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto* mesh = Tests::CreateNavMesh<NavigationMesh>(scene);
    REQUIRE(mesh->Allocate());

    // Tiles with and without geometry
    mesh->BuildTilesAsync({0, 0}, {5, 0});
    context->GetSubsystem<WorkQueue>()->CompleteAll();
    CHECK(mesh->HasTile({0, 0}));

    // Destroy the mesh while a build runs
    mesh->BuildTilesAsync({-1, -1}, {0, 0});
    mesh->GetNode()->Remove();
    context->GetSubsystem<WorkQueue>()->CompleteAll();
}

TEST_CASE("Navigation mesh allocates with any tile and layer count")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto* mesh = Tests::CreateNavMesh<DynamicNavigationMesh>(scene);
    mesh->SetMaxTiles(300);
    mesh->SetMaxLayers(10);
    CHECK(mesh->Allocate());
}

TEST_CASE("Old binary data of navigation components loads")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);

    // Old data has no "Is Enabled" value at the end
    const auto loadOldData = [](Serializable* source, Serializable* dest)
    {
        VectorBuffer data;
        for (const AttributeInfo& attr : *source->GetAttributes())
        {
            if (attr.ShouldSave() && attr.name_ != "Is Enabled")
                data.WriteVariantData(source->GetAttribute(attr.name_));
        }
        data.Seek(0);
        // Load reports the end of the stream at the new attribute
        dest->Load(data);
        CHECK(data.IsEof());
    };

    auto* obstacle = scene->CreateChild()->CreateComponent<Obstacle>();
    obstacle->SetRadius(3.0f);
    obstacle->SetHeight(4.0f);
    auto* loadedObstacle = scene->CreateChild()->CreateComponent<Obstacle>();
    loadOldData(obstacle, loadedObstacle);
    CHECK(loadedObstacle->GetRadius() == 3.0f);
    CHECK(loadedObstacle->GetHeight() == 4.0f);
    CHECK(loadedObstacle->IsEnabled());

    auto* mesh = scene->CreateChild()->CreateComponent<DynamicNavigationMesh>();
    mesh->SetTileSize(48);
    mesh->SetMaxLayers(5);
    mesh->SetDrawObstacles(true);
    auto* loadedMesh = scene->CreateChild()->CreateComponent<DynamicNavigationMesh>();
    loadOldData(mesh, loadedMesh);
    CHECK(loadedMesh->GetTileSize() == 48);
    CHECK(loadedMesh->GetMaxLayers() == 5);
    CHECK(loadedMesh->GetDrawObstacles());
    CHECK(loadedMesh->IsEnabled());
}

TEST_CASE("Navigation components save the enabled flag")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    for (const StringHash type : {NavigationMesh::GetTypeStatic(), DynamicNavigationMesh::GetTypeStatic(),
             Obstacle::GetTypeStatic(), NavArea::GetTypeStatic(), CrowdManager::GetTypeStatic()})
    {
        Component* component = scene->CreateChild()->CreateComponent(type);
        component->SetEnabled(false);
        CHECK(component->GetAttribute("Is Enabled") == Variant(false));
    }
}

TEMPLATE_TEST_CASE("Tile functions work on a cleared navigation mesh", "", NavigationMesh, DynamicNavigationMesh)
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto* mesh = Tests::CreateNavMesh<TestType>(scene);
    REQUIRE(mesh->Rebuild());
    const auto tile = mesh->GetTileData({0, 0});
    mesh->Clear();

    CHECK(mesh->GetAllTileIndices().empty());
    CHECK(mesh->GetTileData({0, 0}).empty());
    CHECK_FALSE(mesh->AddTile(tile));
    mesh->RemoveTile({0, 0});
    mesh->RemoveAllTiles();
}

TEMPLATE_TEST_CASE("Short tile data is rejected", "", NavigationMesh, DynamicNavigationMesh)
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto* mesh = Tests::CreateNavMesh<TestType>(scene);
    REQUIRE(mesh->Rebuild());
    auto tile = mesh->GetTileData({0, 0});
    mesh->RemoveTile({0, 0});

    // Less data than the size says
    auto truncated = tile;
    truncated.resize(truncated.size() / 2);
    CHECK_FALSE(mesh->AddTile(truncated));

    // Size which does not hold a header
    CHECK_FALSE(mesh->AddTile({4, 0, 0, 0, 1, 2, 3, 4}));
    CHECK(mesh->AddTile(tile));
}

TEST_CASE("Nav area IDs are limited to the Detour range")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto* mesh = Tests::CreateNavMesh<NavigationMesh>(scene);
    mesh->SetAreaCost(64, 3.0f);
    CHECK(mesh->GetAreaCost(64) == 1.0f);

    auto* area = scene->CreateChild()->CreateComponent<NavArea>();
    area->SetAreaID(63);
    CHECK(area->GetAreaID() == 63);
    area->SetAreaID(65);
    CHECK(area->GetAreaID() == 1);
}

TEST_CASE("Tile size of the dynamic navigation mesh is limited")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto* mesh = Tests::CreateNavMesh<DynamicNavigationMesh>(scene);
    mesh->SetAttribute("Tile Size", 256);
    CHECK(mesh->GetTileSize() == 255);
}

TEMPLATE_TEST_CASE("Paths report nav areas after a load of navigation data", "", NavigationMesh, DynamicNavigationMesh)
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto* mesh = Tests::CreateNavMesh<TestType>(scene);
    auto* area = mesh->GetNode()->CreateChild("Area")->template CreateComponent<NavArea>();
    area->SetAreaID(3);
    REQUIRE(mesh->Rebuild());
    const Variant data = mesh->GetAttribute("Navigation Data");
    mesh->Clear();
    mesh->SetAttribute("Navigation Data", data);

    ea::vector<NavigationPathPoint> path;
    mesh->FindPath(path, {0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f});
    REQUIRE(!path.empty());
    CHECK(path.front().areaID_ == 3);
}

TEST_CASE("Async tile build reports the new index after an origin shift")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto* mesh = Tests::CreateNavMesh<NavigationMesh>(scene);
    mesh->SetCellSize(0.25f);
    REQUIRE(mesh->Allocate());

    ea::vector<IntVector2> built;
    mesh->BuildTilesAsync({0, 0}, {0, 0}, nullptr, [&](const IntVector2& index, bool) { built.push_back(index); });

    VariantMap eventData;
    eventData[WorldOriginUpdate::P_DELTA] = IntVector3{8, 0, 0};
    scene->SendEvent(E_WORLDORIGINUPDATE, eventData);
    context->GetSubsystem<WorkQueue>()->CompleteAll();

    CHECK(built == ea::vector<IntVector2>{{-1, 0}});
    CHECK(mesh->HasTile({-1, 0}));
}

TEST_CASE("Region minimum size is the side of a square in cells")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto* mesh = Tests::CreateNavMesh<NavigationMesh>(scene);
    // The agent radius removes 2 cells on each side: 36 and 256 cells stay, the limit is 64 cells
    const float size = GENERATE(2.0f, 4.0f);
    Tests::CreateNavBox(mesh->GetNode(), {3.2f, 3.0f, 3.2f}, {size, 0.2f, size});
    REQUIRE(mesh->Rebuild());

    const Vector3 top{3.2f, 3.1f, 3.2f};
    dtPolyRef ref{};
    mesh->FindNearestPoint(top, {0.2f, 0.5f, 0.2f}, nullptr, &ref);
    CHECK((ref != 0) == (size == 4.0f));
}

#endif
