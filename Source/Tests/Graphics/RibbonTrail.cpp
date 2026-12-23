// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/OctreeQuery.h>
#include <Urho3D/Graphics/RibbonTrail.h>
#include <Urho3D/Scene/Node.h>

TEST_CASE("RibbonTrail without points ignores a ray query")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto node = MakeShared<Node>(context);
    auto trail = node->CreateComponent<RibbonTrail>();

    ea::vector<RayQueryResult> results;
    const RayOctreeQuery query(results, Ray(Vector3::UP, Vector3::DOWN), RAY_TRIANGLE, 10.0f, DRAWABLE_GEOMETRY);
    trail->ProcessRayQuery(query, results);

    CHECK(results.empty());
}

TEST_CASE("A new RibbonTrail has the default tail column")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto node = MakeShared<Node>(context);
    auto trail = node->CreateComponent<RibbonTrail>();

    CHECK(trail->GetAttribute("Tail Column") == trail->GetAttributeDefault("Tail Column"));
}
