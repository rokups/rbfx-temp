// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Texture2D.h>
#include <Urho3D/Resource/ResourceCache.h>

#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/RenderInterface.h>

TEST_CASE("RML texture is released with its handle")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto cache = context->GetSubsystem<ResourceCache>();

    auto texture = MakeShared<Texture2D>(context);
    texture->SetName("RmlRendererTest");
    cache->AddManualResource(texture);
    const int refs = texture->Refs();

    Rml::RenderInterface* renderer = Rml::GetRenderInterface();
    Rml::TextureHandle handle{};
    Rml::Vector2i size;
    REQUIRE(renderer->LoadTexture(handle, size, "RmlRendererTest"));
    renderer->ReleaseTexture(handle);

    CHECK(texture->Refs() == refs);
    cache->ReleaseResource(Texture2D::GetTypeStatic(), "RmlRendererTest", true);
}

TEST_CASE("RML texture load fails for a missing file")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    Rml::TextureHandle handle{};
    Rml::Vector2i size;
    CHECK_FALSE(Rml::GetRenderInterface()->LoadTexture(handle, size, "RmlRendererTestMissing.png"));
}
