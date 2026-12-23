// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/GlobalIllumination.h>
#include <Urho3D/Graphics/LightBaker.h>
#include <Urho3D/Graphics/Octree.h>
#include <Urho3D/Scene/Scene.h>

TEST_CASE("Light bake without a scene or an Octree does not start")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto detached = MakeShared<LightBaker>(context);
    detached->Bake();

    auto scene = MakeShared<Scene>(context);
    scene->CreateComponent<GlobalIllumination>();
    scene->CreateComponent<LightBaker>()->Bake();
}
