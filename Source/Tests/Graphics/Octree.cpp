// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Octree.h>
#include <Urho3D/Graphics/Zone.h>
#include <Urho3D/Scene/Scene.h>

TEST_CASE("Octree zone query follows added and removed zones")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto scene = MakeShared<Scene>(context);
    auto octree = scene->CreateComponent<Octree>();
    const auto createZone = [&](float x)
    {
        auto node = scene->CreateChild();
        node->SetPosition({x, 0.0f, 0.0f});
        auto zone = node->CreateComponent<Zone>();
        zone->SetBoundingBox({-1.0f, 1.0f});
        return zone;
    };

    Zone* first = createZone(0.0f);
    Zone* second = createZone(100.0f);
    CHECK(octree->QueryZone({100.0f, 0.0f, 0.0f}, DEFAULT_ZONEMASK).zone_ == second);

    Tests::RunFrame(context, 0.1f);
    FrameInfo frame;
    octree->Update(frame);

    first->Remove();
    CHECK(octree->QueryZone({100.0f, 0.0f, 0.0f}, DEFAULT_ZONEMASK).zone_ == second);
}
