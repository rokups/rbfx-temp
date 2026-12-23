// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Geometry.h>
#include <Urho3D/Graphics/IndexBuffer.h>
#include <Urho3D/Graphics/Model.h>
#include <Urho3D/Graphics/OctreeQuery.h>
#include <Urho3D/Graphics/StaticModelGroup.h>
#include <Urho3D/Graphics/VertexBuffer.h>
#include <Urho3D/Scene/Scene.h>

TEST_CASE("StaticModelGroup drops destroyed instance nodes when a node is added")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto group = scene->CreateChild()->CreateComponent<StaticModelGroup>();
    Node* first = scene->CreateChild();
    Node* second = scene->CreateChild();
    group->AddInstanceNode(first);
    group->AddInstanceNode(second);
    first->Remove();

    Node* third = scene->CreateChild();
    group->AddInstanceNode(third);

    CHECK(group->GetNumInstanceNodes() == 2);
    CHECK(group->GetNodeIDsAttr() == VariantVector{2u, second->GetID(), third->GetID()});
}

TEST_CASE("StaticModelGroup limits the instance count that has no node IDs")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto group = MakeShared<StaticModelGroup>(context);

    group->SetNodeIDsAttr({1000000u});
    CHECK(group->GetNodeIDsAttr().size() <= 1025);

    // The editor adds slots with a larger count
    group->SetNodeIDsAttr({3u, 5u});
    CHECK(group->GetNodeIDsAttr() == VariantVector{3u, 5u, 0u, 0u});

    group->SetNodeIDsAttr({0u});
    CHECK(group->GetNodeIDsAttr() == VariantVector{0u});
}

TEST_CASE("StaticModelGroup tests triangles for UV ray queries")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    // Position and texture coordinates
    const float vertices[] = {0, 0, 0, 0, 0, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0};
    const unsigned short indices[] = {0, 1, 2};
    auto vb = MakeShared<VertexBuffer>(context);
    vb->SetShadowed(true);
    vb->SetSize(3, MASK_POSITION | MASK_TEXCOORD1);
    vb->Update(vertices);
    auto ib = MakeShared<IndexBuffer>(context);
    ib->SetShadowed(true);
    ib->SetSize(3, false);
    ib->Update(indices);
    auto geometry = MakeShared<Geometry>(context);
    geometry->SetVertexBuffer(0, vb);
    geometry->SetIndexBuffer(ib);
    geometry->SetDrawRange(TRIANGLE_LIST, 0, 3);
    auto model = MakeShared<Model>(context);
    model->SetNumGeometries(1);
    model->SetGeometry(0, 0, geometry);
    model->SetBoundingBox({Vector3::ZERO, Vector3::ONE});

    auto scene = MakeShared<Scene>(context);
    auto group = scene->CreateChild()->CreateComponent<StaticModelGroup>();
    group->SetModel(model);
    group->AddInstanceNode(scene->CreateChild());

    const auto castRay = [&](float x, float y)
    {
        ea::vector<RayQueryResult> results;
        RayOctreeQuery query(results, Ray({x, y, -1.0f}, Vector3::FORWARD), RAY_TRIANGLE_UV);
        group->ProcessRayQuery(query, results);
        return results;
    };

    CHECK(castRay(0.9f, 0.9f).empty());
    const auto hits = castRay(0.25f, 0.5f);
    REQUIRE(hits.size() == 1);
    CHECK(hits[0].textureUV_.Equals(Vector2(0.25f, 0.5f)));
}
