// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Terrain.h>
#include <Urho3D/Graphics/TerrainPatch.h>
#include <Urho3D/Graphics/VertexBuffer.h>
#include <Urho3D/Resource/Image.h>
#include <Urho3D/Scene/Scene.h>

namespace
{

Terrain* CreateTestTerrain(Scene* scene)
{
    // 2x2 patches
    auto image = MakeShared<Image>(scene->GetContext());
    image->SetSize(65, 65, 1);
    image->Clear(Color::BLACK);

    auto terrain = scene->CreateChild()->CreateComponent<Terrain>();
    terrain->SetPatchSize(32);
    terrain->SetHeightMap(image);
    return terrain;
}

}

TEST_CASE("Terrain patches get lightmap coordinates from the attribute")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Terrain* terrain = CreateTestTerrain(scene);
    TerrainPatch* patch = terrain->GetPatch(1, 1);
    REQUIRE(patch);
    REQUIRE_FALSE(patch->GetVertexBuffer()->GetElementMask().Test(MASK_TEXCOORD2));

    terrain->SetAttribute("Bake Lightmap", true);
    terrain->ApplyAttributes();

    CHECK(terrain->GetPatch(1, 1)->GetVertexBuffer()->GetElementMask().Test(MASK_TEXCOORD2));
}

TEST_CASE("Terrain removes its patches with the height map")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Terrain* terrain = CreateTestTerrain(scene);
    REQUIRE(terrain->GetNode()->GetNumChildren() == 4);

    terrain->SetHeightMap(nullptr);

    CHECK(terrain->GetNode()->GetNumChildren() == 0);
}

TEST_CASE("Terrain removes its patches when the component is removed")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    SharedPtr<Terrain> terrain{CreateTestTerrain(scene)};
    Node* node = terrain->GetNode();

    terrain->Remove();
    CHECK(node->GetNumChildren() == 0);

    node->AddComponent(terrain, 0);
    terrain->ApplyAttributes();
    terrain->SetHeightMap(terrain->GetHeightMap());
    REQUIRE(terrain->GetPatch(1, 1));
    CHECK(terrain->GetPatch(1, 1)->GetVertexBuffer()->GetVertexCount() > 0);
}

TEST_CASE("Terrain debug draw skips a removed patch")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Terrain* terrain = CreateTestTerrain(scene);

    terrain->GetPatch(1, 1)->GetNode()->Remove();
    REQUIRE_FALSE(terrain->GetPatch(1, 1));

    terrain->DrawDebugGeometry(nullptr, false);
}

TEST_CASE("Terrain rebuilds only the patches with changed heights")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Terrain* terrain = CreateTestTerrain(scene);

    // A rebuild overwrites the marker in the first vertex
    const auto getMarker = [&](int x) -> float&
    { return *reinterpret_cast<float*>(terrain->GetPatch(x, 0)->GetVertexBuffer()->GetShadowData()); };
    getMarker(0) = 123.0f;
    getMarker(1) = 123.0f;

    terrain->ApplyHeightMap();
    CHECK(getMarker(0) == 123.0f);
    CHECK(getMarker(1) == 123.0f);

    // A change of one height on the border of two patches
    terrain->GetHeightMap()->SetPixel(32, 54, Color::WHITE);
    terrain->ApplyHeightMap();
    CHECK(getMarker(0) != 123.0f);
    CHECK(getMarker(1) != 123.0f);
}
