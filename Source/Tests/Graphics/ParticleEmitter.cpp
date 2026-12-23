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
