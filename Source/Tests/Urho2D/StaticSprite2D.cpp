// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Texture2D.h>
#include <Urho3D/Scene/Scene.h>
#include <Urho3D/Urho2D/Sprite2D.h>
#include <Urho3D/Urho2D/StaticSprite2D.h>

using namespace Urho3D;

namespace
{

/// Create a sprite of 32x32 pixels. A headless texture that is loaded from a file has no size.
StaticSprite2D* CreateSprite(Scene* scene)
{
    auto texture = MakeShared<Texture2D>(scene->GetContext());
    texture->SetSize(32, 32, TextureFormat::TEX_FORMAT_RGBA8_UNORM);
    auto source = MakeShared<Sprite2D>(scene->GetContext());
    source->SetTexture(texture);
    source->SetRectangle({0, 0, 32, 32});

    auto sprite = scene->CreateChild()->CreateComponent<StaticSprite2D>();
    sprite->SetSprite(source);
    return sprite;
}

int GetBatchDrawOrder(StaticSprite2D* sprite, int layer, int orderInLayer)
{
    sprite->SetLayer(layer);
    sprite->SetOrderInLayer(orderInLayer);
    return sprite->GetSourceBatches()[0].drawOrder_;
}

} // namespace

TEST_CASE("Draw order of 2D drawables keeps the layers")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto sprite = CreateSprite(scene);

    CHECK(GetBatchDrawOrder(sprite, 1, 5) == (1 << 16) + 5);
    CHECK(GetBatchDrawOrder(sprite, 10, -100) > GetBatchDrawOrder(sprite, 9, 0));
    CHECK(GetBatchDrawOrder(sprite, 10, -100) < GetBatchDrawOrder(sprite, 10, 0));
    CHECK(GetBatchDrawOrder(sprite, 0, 70000) > GetBatchDrawOrder(sprite, 0, 1));
}

TEST_CASE("Flip of StaticSprite2D moves a custom hot spot")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto sprite = CreateSprite(scene);
    sprite->SetUseHotSpot(true);
    sprite->SetHotSpot(Vector2::ZERO);
    sprite->SetFlipX(true);

    CHECK(sprite->GetSourceBatches()[0].vertices_[0].position_.Equals(Vector3(-0.32f, 0.0f, 0.0f)));
}

TEST_CASE("Empty Sprite attribute clears the sprite")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto sprite = CreateSprite(scene);

    sprite->SetAttribute("Sprite", ResourceRef(Sprite2D::GetTypeStatic()));

    CHECK_FALSE(sprite->GetSprite());
    CHECK(sprite->GetSourceBatches()[0].vertices_.empty());
}
