// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Material.h>
#include <Urho3D/Graphics/Texture2D.h>
#include <Urho3D/Scene/Scene.h>
#include <Urho3D/Urho2D/Renderer2D.h>

using namespace Urho3D;

TEST_CASE("Renderer2D releases the materials of unused textures")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto renderer = scene->CreateComponent<Renderer2D>();

    auto used = MakeShared<Texture2D>(context);
    auto released = MakeShared<Texture2D>(context);
    renderer->GetMaterial(used, BLEND_ALPHA);
    renderer->GetMaterial(released, BLEND_ALPHA);

    WeakPtr<Texture2D> weak(released);
    released = nullptr;
    // A new texture triggers the cleanup.
    auto other = MakeShared<Texture2D>(context);
    renderer->GetMaterial(other, BLEND_ALPHA);

    CHECK(weak.Expired());
    CHECK(used->Refs() == 2);
}
