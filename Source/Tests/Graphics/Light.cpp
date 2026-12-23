// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Light.h>
#include <Urho3D/Graphics/Octree.h>
#include <Urho3D/Graphics/OctreeQuery.h>
#include <Urho3D/Scene/Scene.h>

TEST_CASE("Light near/far ratio attribute is clamped")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto light = MakeShared<Light>(context);

    light->SetAttribute("Near/Farclip Ratio", 2.0f);
    CHECK(light->GetShadowNearFarRatio() == 0.5f);
    light->SetAttribute("Near/Farclip Ratio", -1.0f);
    CHECK(light->GetShadowNearFarRatio() == 0.0f);
}

TEST_CASE("Spot light with zero FOV has finite cutoff parameters")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto light = MakeShared<Light>(context);
    light->SetLightType(LIGHT_SPOT);
    light->SetFov(0.0f);

    CHECK(std::isfinite(light->GetCutoffParams().second));
}

TEST_CASE("Light OBB ray query returns a world distance on a scaled and rotated node")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto octree = scene->CreateComponent<Octree>();
    Node* node = scene->CreateChild();
    node->SetScale(4.0f);
    node->SetRotation({45.0f, Vector3::UP});
    auto light = node->CreateComponent<Light>();
    light->SetRange(1.0f);

    ea::vector<RayQueryResult> results;
    RayOctreeQuery query(results, Ray({0.0f, 0.0f, -10.0f}, Vector3::FORWARD), RAY_OBB, M_INFINITY, DRAWABLE_LIGHT);
    octree->Raycast(query);

    // The corner of the rotated box points at the ray
    REQUIRE(results.size() == 1);
    CHECK(results[0].distance_ == Catch::Approx(10.0f - Sqrt(2.0f)));
}
