// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Octree.h>
#include <Urho3D/Graphics/ParticleEffect.h>
#include <Urho3D/Graphics/ParticleEmitter.h>
#include <Urho3D/Scene/Scene.h>

TEST_CASE("ParticleEmitter finishes without a view")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto effect = MakeShared<ParticleEffect>(context);
    effect->SetActiveTime(0.1f);
    effect->SetInactiveTime(0.0f);
    effect->SetMinTimeToLive(0.1f);
    effect->SetMaxTimeToLive(0.1f);

    auto scene = MakeShared<Scene>(context);
    scene->CreateComponent<Octree>();

    WeakPtr<Node> removedNode{scene->CreateChild()};
    auto nodeEmitter = removedNode->CreateComponent<ParticleEmitter>();
    nodeEmitter->SetEffect(effect);
    nodeEmitter->SetAutoRemoveMode(REMOVE_NODE);

    SharedPtr<Node> keptNode{scene->CreateChild()};
    WeakPtr<ParticleEmitter> removedEmitter{keptNode->CreateComponent<ParticleEmitter>()};
    removedEmitter->SetEffect(effect);
    removedEmitter->SetAutoRemoveMode(REMOVE_COMPONENT);

    Tests::RunFrame(context, 1.0f, 0.05f);

    CHECK(removedNode.Expired());
    CHECK(removedEmitter.Expired());
    CHECK(keptNode->GetParent() == scene);
}

TEST_CASE("ParticleEmitter ignores damaged particle data")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto node = MakeShared<Node>(context);
    auto emitter = node->CreateComponent<ParticleEmitter>();

    // The record stops after the velocity
    emitter->SetAttribute("Particles", VariantVector{2, Vector3::ONE});
    CHECK(emitter->GetNumParticles() == 2);

    emitter->SetAttribute("Particles", VariantVector{M_MAX_INT});
    CHECK(emitter->GetNumParticles() == MAX_SERIALIZED_BILLBOARDS);
}

TEST_CASE("ParticleEmitter skips the frames that a long time step passes")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto effect = MakeShared<ParticleEffect>(context);
    effect->SetUpdateInvisible(true);
    effect->SetMinEmissionRate(100.0f);
    effect->SetMaxEmissionRate(100.0f);
    effect->SetMinTimeToLive(10.0f);
    effect->SetMaxTimeToLive(10.0f);
    effect->SetColorFrames({{Color::RED, 0.0f}, {Color::GREEN, 0.01f}, {Color::BLUE, 0.02f}});
    effect->SetTextureFrames({});
    effect->AddTextureTime(Rect::ZERO, 0.0f);
    effect->AddTextureTime(Rect::ZERO, 0.01f);
    effect->AddTextureTime(Rect::POSITIVE, 0.02f);

    auto scene = MakeShared<Scene>(context);
    scene->CreateComponent<Octree>();
    auto emitter = scene->CreateChild()->CreateComponent<ParticleEmitter>();
    emitter->SetEffect(effect);

    Tests::RunFrame(context, 0.1f, 0.1f);

    Billboard* billboard = emitter->GetBillboard(0);
    REQUIRE(billboard->enabled_);
    CHECK(billboard->color_ == Color::BLUE);
    CHECK(billboard->uv_ == Rect::POSITIVE);
}

TEST_CASE("ParticleEmitter uses the particle count of the effect for saved particles")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto effect = MakeShared<ParticleEffect>(context);
    effect->SetNumParticles(5);

    auto node = MakeShared<Node>(context);
    auto emitter = node->CreateComponent<ParticleEmitter>();
    emitter->SetEffect(effect);

    emitter->SetAttribute("Particles", VariantVector{20});
    emitter->SetAttribute("Billboards", VariantVector{20});

    CHECK(emitter->GetNumParticles() == 5);
    CHECK(emitter->GetNumBillboards() == 5);
}

TEST_CASE("ParticleEmitter reset restarts the active period")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto effect = MakeShared<ParticleEffect>(context);
    effect->SetUpdateInvisible(true);
    effect->SetActiveTime(1.0f);

    auto scene = MakeShared<Scene>(context);
    scene->CreateComponent<Octree>();
    auto emitter = scene->CreateChild()->CreateComponent<ParticleEmitter>();
    emitter->SetEffect(effect);

    Tests::RunFrame(context, 0.8f, 0.05f);
    emitter->Reset();
    Tests::RunFrame(context, 0.5f, 0.05f);

    CHECK(emitter->IsEmitting());
}
