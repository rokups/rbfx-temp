// Copyright (c) 2023-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "Urho3D/Core/Context.h"
#include "Urho3D/Scene/Scene.h"
#include "Urho3D/Scene/SceneEvents.h"
#include "Urho3D/Graphics/Animation.h"
#include "Urho3D/Physics/PhysicsEvents.h"
#include "Urho3D/Physics/TriggerAnimator.h"

#include "Urho3D/Graphics/AnimationController.h"
#include "Urho3D/Resource/ResourceCache.h"

namespace Urho3D
{

TriggerAnimator::TriggerAnimator(Context* context)
    : BaseClassName(context)
{
}

TriggerAnimator::~TriggerAnimator()
{
}

void TriggerAnimator::RegisterObject(Context* context)
{
    context->AddFactoryReflection<TriggerAnimator>(Category_Physics);

    URHO3D_MIXED_ACCESSOR_ATTRIBUTE("Enter Animation", GetEnterAnimationAttr, SetEnterAnimationAttr, ResourceRef,
        ResourceRef(Animation::GetTypeStatic()), AM_DEFAULT);
    URHO3D_MIXED_ACCESSOR_ATTRIBUTE("Exit Animation", GetExitAnimationAttr, SetExitAnimationAttr, ResourceRef,
        ResourceRef(Animation::GetTypeStatic()), AM_DEFAULT);
    URHO3D_ATTRIBUTE("Is Entered", bool, isEntered_, false, AM_DEFAULT);
    
}

void TriggerAnimator::SetEnterAnimationAttr(const ResourceRef& value)
{
    auto* cache = GetSubsystem<ResourceCache>();
    enterAnimation_ = cache->GetResource<Animation>(value.name_);
}

ResourceRef TriggerAnimator::GetEnterAnimationAttr() const
{
    return GetResourceRef(enterAnimation_, Animation::GetTypeStatic());
}

void TriggerAnimator::SetEnterAnimation(Animation* value)
{
    enterAnimation_ = value;
}

void TriggerAnimator::SetExitAnimationAttr(const ResourceRef& value)
{
    auto* cache = GetSubsystem<ResourceCache>();
    exitAnimation_ = cache->GetResource<Animation>(value.name_);
}

ResourceRef TriggerAnimator::GetExitAnimationAttr() const
{
    return GetResourceRef(exitAnimation_, Animation::GetTypeStatic());
}

void TriggerAnimator::SetExitAnimation(Animation* value)
{
    exitAnimation_ = value;
}

void TriggerAnimator::OnEnter()
{
}

void TriggerAnimator::OnExit()
{
}

bool TriggerAnimator::Filter(Node* node)
{
    return true;
}

void TriggerAnimator::OnNodeSet(Node* previousNode, Node* currentNode)
{
    Component::OnNodeSet(previousNode, currentNode);
    UpdateSubscriptions();
}

void TriggerAnimator::OnSetEnabled()
{
    Component::OnSetEnabled();
    UpdateSubscriptions();
}

void TriggerAnimator::RegisterEnter(Node* node)
{
    if (!node)
        return;

    if (!Filter(node))
        return;

    if (activeCollisions_.empty())
    {
        if (!isEntered_)
        {
            isEntered_ = true;
            StartAnimation(enterAnimation_);
            OnEnter();
        }
    }
    const WeakPtr<Node> weakNode{node};
    if (!activeCollisions_.contains(weakNode))
        activeCollisions_.push_back(weakNode);
}

void TriggerAnimator::RegisterExit(Node* node)
{
    if (!node)
        return;
    activeCollisions_.erase_first(WeakPtr<Node>{node});
    CheckExit();
}

void TriggerAnimator::HandleScenePostUpdate()
{
    const auto size = activeCollisions_.size();
    ea::erase_if(activeCollisions_, [](const WeakPtr<Node>& node) { return !node; });
    if (size != activeCollisions_.size())
        CheckExit();
}

void TriggerAnimator::OnSceneSet(Scene* previousScene, Scene* scene)
{
    if (scene)
        SubscribeToEvent(scene, E_SCENEPOSTUPDATE, &TriggerAnimator::HandleScenePostUpdate);
    else
        UnsubscribeFromEvent(E_SCENEPOSTUPDATE);
}

void TriggerAnimator::CheckExit()
{
    if (activeCollisions_.empty())
    {
        if (isEntered_)
        {
            isEntered_ = false;
            StartAnimation(exitAnimation_);
            OnExit();
        }
    }
}

void TriggerAnimator::HandleNodeCollisionStart(StringHash eventType, VariantMap& eventData)
{
    using namespace NodeCollisionStart;

    Node* other = static_cast<Node*>(eventData[P_OTHERNODE].GetVoidPtr());
    RegisterEnter(other);
}

void TriggerAnimator::HandleNodeCollisionEnd(StringHash eventType, VariantMap& eventData)
{
    using namespace NodeCollisionEnd;

    const auto other = static_cast<Node*>(eventData[P_OTHERNODE].GetVoidPtr());
    RegisterExit(other);
}

void TriggerAnimator::UpdateSubscriptions()
{
    const bool subscribe = GetNode() != nullptr && IsEnabledEffective();
    if (subscribe != isSubscribed_)
    {
        isSubscribed_ = subscribe;
        if (isSubscribed_)
        {
            SubscribeToEvent(GetNode(), E_NODECOLLISIONSTART, URHO3D_HANDLER(TriggerAnimator, HandleNodeCollisionStart));
            SubscribeToEvent(GetNode(), E_NODECOLLISIONEND, URHO3D_HANDLER(TriggerAnimator, HandleNodeCollisionEnd));
        }
        else
        {
            UnsubscribeFromEvent(E_NODECOLLISIONSTART);
            UnsubscribeFromEvent(E_NODECOLLISIONEND);
            // No end events arrive from now on, so the set would keep nodes that leave
            activeCollisions_.clear();
        }
    }
}

void TriggerAnimator::StartAnimation(Animation* animation)
{
    if (!animation)
        return;

    const auto animationController = GetNode()->GetComponent<AnimationController>();
    if (!animationController)
    {
        URHO3D_LOGERROR("TriggerAnimator can't start animation: no AnimationController found");
        return;
    }

    AnimationParameters animationParameters{animation};
    animationParameters.removeOnZeroWeight_ = true;

    if (animationController->GetNumAnimations() > 0)
    {
        const auto otherAnimation = (animation == enterAnimation_) ? exitAnimation_ : enterAnimation_;
        const auto existingAnimationIndex = animationController->FindLastAnimation(otherAnimation);
        if (existingAnimationIndex != M_MAX_UNSIGNED)
        {
            const auto state = animationController->GetAnimationParameters(existingAnimationIndex);
            const auto time = state.GetTime() / (state.GetAnimation()->GetLength() + ea::numeric_limits<float>::epsilon());

            animationParameters.Time((1.0f - time) * animation->GetLength());
        }
    }
    animationController->PlayExistingExclusive(animationParameters);
}

} // namespace Urho3D
