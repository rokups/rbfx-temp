// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Texture2D.h>
#include <Urho3D/Resource/ResourceCache.h>
#include <Urho3D/Resource/XMLFile.h>
#include <Urho3D/Scene/Scene.h>
#include <Urho3D/Urho2D/ParticleEffect2D.h>
#include <Urho3D/Urho2D/ParticleEmitter2D.h>
#include <Urho3D/Urho2D/Sprite2D.h>

using namespace Urho3D;

TEST_CASE("ParticleEmitter2D without effect has no particles")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto emitter = scene->CreateChild()->CreateComponent<ParticleEmitter2D>();
    emitter->SetEffect(context->GetSubsystem<ResourceCache>()->GetResource<ParticleEffect2D>("Urho2D/sun.pex"));
    Tests::RunFrame(context, 0.5f);
    REQUIRE_FALSE(emitter->GetSourceBatches()[0].vertices_.empty());

    emitter->SetEffect(nullptr);
    CHECK(emitter->GetSourceBatches()[0].vertices_.empty());
}

TEST_CASE("ParticleEmitter2D set up outside a scene has a material")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto node = MakeShared<Node>(context);
    auto emitter = node->CreateComponent<ParticleEmitter2D>();
    emitter->SetEffect(context->GetSubsystem<ResourceCache>()->GetResource<ParticleEffect2D>("Urho2D/sun.pex"));

    auto scene = MakeShared<Scene>(context);
    scene->AddChild(node);
    CHECK(emitter->GetSourceBatches()[0].material_);
}

TEST_CASE("Life span of ParticleEffect2D stays positive")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto effect = MakeShared<ParticleEffect2D>(context);
    effect->SetParticleLifeSpan(0.0f);
    CHECK(effect->GetParticleLifeSpan() == 0.01f);
}

TEST_CASE("Code-created ParticleEffect2D emits")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto effect = MakeShared<ParticleEffect2D>(context);
    auto scene = MakeShared<Scene>(context);
    auto emitter = scene->CreateChild()->CreateComponent<ParticleEmitter2D>();
    emitter->SetEffect(effect);
    auto texture = MakeShared<Texture2D>(context);
    texture->SetSize(32, 32, TextureFormat::TEX_FORMAT_RGBA8_UNORM);
    auto sprite = MakeShared<Sprite2D>(context);
    sprite->SetTexture(texture);
    sprite->SetRectangle({0, 0, 32, 32});
    emitter->SetSprite(sprite);
    Tests::RunFrame(context, 0.5f);

    CHECK_FALSE(emitter->GetSourceBatches()[0].vertices_.empty());
}

TEST_CASE("Blend mode override of ParticleEmitter2D survives a save")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto effect = context->GetSubsystem<ResourceCache>()->GetResource<ParticleEffect2D>("Urho2D/sun.pex");
    auto scene = MakeShared<Scene>(context);
    Node* node = scene->CreateChild();
    auto emitter = node->CreateComponent<ParticleEmitter2D>();
    emitter->SetEffect(effect);

    for (const BlendMode blendMode : {BLEND_ALPHA, BLEND_ADDALPHA})
    {
        emitter->SetBlendMode(blendMode);
        XMLFile file(context);
        XMLElement root = file.CreateRoot("node");
        REQUIRE(node->SaveXML(root));
        auto copy = scene->CreateChild();
        REQUIRE(copy->LoadXML(root));
        CHECK(copy->GetComponent<ParticleEmitter2D>()->GetBlendMode() == blendMode);
    }
}
