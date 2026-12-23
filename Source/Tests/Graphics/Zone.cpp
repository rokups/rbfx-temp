// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Octree.h>
#include <Urho3D/Graphics/StaticModel.h>
#include <Urho3D/Graphics/Zone.h>
#include <Urho3D/Scene/Scene.h>

TEST_CASE("Zone priority change clears the cached zone of the drawables")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    scene->CreateComponent<Octree>();
    auto zone = scene->CreateChild()->CreateComponent<Zone>();
    auto drawable = scene->CreateChild()->CreateComponent<StaticModel>();
    drawable->SetZone(zone);

    zone->SetPriority(1);
    CHECK(drawable->GetMutableCachedZone().zone_ == nullptr);

    MakeShared<Zone>(context)->SetPriority(1);
}
