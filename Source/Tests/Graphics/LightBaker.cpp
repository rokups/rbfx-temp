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

#if URHO3D_GLOW
TEST_CASE("Light bake raises a zero lightmap size and zero sample counts")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    scene->CreateComponent<Octree>();
    scene->CreateComponent<GlobalIllumination>();
    auto baker = scene->CreateComponent<LightBaker>();
    const char* names[] = {"Lightmap Size", "Direct Samples (Lightmap)", "Direct Samples (Light Probes)",
        "Indirect Samples (Texture)", "Indirect Samples (Light Probes)"};
    for (const char* name : names)
        baker->SetAttribute(name, 0u);

    // The scene has no file name, so the bake stops after the settings update
    baker->Bake();
    for (const char* name : names)
        CHECK(baker->GetAttribute(name).GetUInt() >= 1u);
    CHECK(baker->GetAttribute("Lightmap Size").GetUInt() == 3u);
}
#endif
