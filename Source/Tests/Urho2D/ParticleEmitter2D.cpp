// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Resource/ResourceCache.h>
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
