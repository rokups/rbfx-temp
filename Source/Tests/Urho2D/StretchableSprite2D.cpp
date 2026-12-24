// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Texture2D.h>
#include <Urho3D/Scene/Scene.h>
#include <Urho3D/Urho2D/Sprite2D.h>
#include <Urho3D/Urho2D/StretchableSprite2D.h>

using namespace Urho3D;

namespace
{

/// Create a sprite of the upper left 16x16 pixels of a 64x64 texture.
/// A headless texture that is loaded from a file has no size.
StretchableSprite2D* CreateSprite(Scene* scene)
{
    auto texture = MakeShared<Texture2D>(scene->GetContext());
    texture->SetSize(64, 64, TextureFormat::TEX_FORMAT_RGBA8_UNORM);
    auto source = MakeShared<Sprite2D>(scene->GetContext());
    source->SetTexture(texture);
    source->SetRectangle({0, 0, 16, 16});

    auto sprite = scene->CreateChild()->CreateComponent<StretchableSprite2D>();
    sprite->SetSprite(source);
    return sprite;
}

} // namespace

TEST_CASE("Border change of StretchableSprite2D updates the vertices")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto sprite = CreateSprite(scene);
    CHECK(sprite->GetSourceBatches()[0].vertices_.size() == 4);

    sprite->SetBorder({4, 4, 4, 4});
    CHECK(sprite->GetSourceBatches()[0].vertices_.size() == 4 * 9);
}

TEST_CASE("Borders of StretchableSprite2D stay in the sprite rectangle")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto sprite = CreateSprite(scene);
    sprite->SetBorder({4, 4, 4, 4});
    sprite->SetFlip(true, false);

    for (const Vertex2D& vertex : sprite->GetSourceBatches()[0].vertices_)
    {
        CHECK((vertex.uv_.x_ >= 0.0f && vertex.uv_.x_ <= 0.25f));
        CHECK((vertex.uv_.y_ >= 0.0f && vertex.uv_.y_ <= 0.25f));
    }
}
