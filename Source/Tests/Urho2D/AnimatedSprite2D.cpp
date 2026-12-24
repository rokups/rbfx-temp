// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/DrawableEvents.h>
#include <Urho3D/Resource/ResourceCache.h>
#include <Urho3D/Scene/Scene.h>
#include <Urho3D/Urho2D/AnimatedSprite2D.h>
#include <Urho3D/Urho2D/AnimationSet2D.h>

using namespace Urho3D;

TEST_CASE("AnimatedSprite2D survives a reload of the animation set")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto cache = context->GetSubsystem<ResourceCache>();
    auto animationSet = cache->GetTempResource<AnimationSet2D>("Urho2D/imp/imp.scml");
    REQUIRE(animationSet);

    auto scene = MakeShared<Scene>(context);
    auto sprite = scene->CreateChild()->CreateComponent<AnimatedSprite2D>();
    sprite->SetAnimationSet(animationSet);
    sprite->SetAnimation(animationSet->GetAnimation(0), LM_FORCE_LOOPED);

    REQUIRE(cache->ReloadResource(animationSet));
    Tests::RunFrame(context, 0.1f);

    CHECK(sprite->GetAnimation() == animationSet->GetAnimation(0));
    CHECK(sprite->GetLoopMode() == LM_FORCE_LOOPED);
    CHECK_FALSE(sprite->GetSourceBatches()[0].vertices_.empty());
}

TEST_CASE("AnimationFinished handler can remove the node")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto animationSet = context->GetSubsystem<ResourceCache>()->GetResource<AnimationSet2D>("Urho2D/imp/imp.scml");
    REQUIRE(animationSet);

    auto scene = MakeShared<Scene>(context);
    WeakPtr<Node> node(scene->CreateChild());
    auto sprite = node->CreateComponent<AnimatedSprite2D>();
    sprite->SetAnimationSet(animationSet);
    sprite->SetAnimation(animationSet->GetAnimation(0), LM_FORCE_CLAMPED);

    bool finished = false;
    node->SubscribeToEvent(node, E_ANIMATIONFINISHED, [&]
    {
        finished = true;
        node->Remove();
    });
    for (unsigned i = 0; i < 100 && !finished; ++i)
        Tests::RunFrame(context, 0.1f);

    CHECK(finished);
    CHECK(node.Expired());
}

TEST_CASE("Loop mode applies to the current animation")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto animationSet = context->GetSubsystem<ResourceCache>()->GetResource<AnimationSet2D>("Urho2D/imp/imp.scml");
    REQUIRE(animationSet);

    auto scene = MakeShared<Scene>(context);
    Node* node = scene->CreateChild();
    auto sprite = node->CreateComponent<AnimatedSprite2D>();
    sprite->SetAnimationSet(animationSet);
    // The same order as the attributes of a saved scene.
    sprite->SetAnimation(animationSet->GetAnimation(0), LM_FORCE_LOOPED);
    sprite->SetLoopMode(LM_FORCE_CLAMPED);

    ea::vector<bool> looped;
    node->SubscribeToEvent(node, E_ANIMATIONFINISHED,
        [&](VariantMap& eventData) { looped.push_back(eventData[AnimationFinished::P_LOOPED].GetBool()); });
    for (unsigned i = 0; i < 100; ++i)
        Tests::RunFrame(context, 0.1f);

    CHECK(looped == ea::vector<bool>{false});
}
