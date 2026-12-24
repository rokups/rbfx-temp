// Copyright (c) 2008-2022 the Urho3D project.
// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "Urho3D/Precompiled.h"

#include "Urho3D/Graphics/DrawableEvents.h"
#include "Urho3D/Scene/Component.h"
#include "Urho3D/Scene/Node.h"
#include "Urho3D/Urho2D/SpriterInstance2D.h"

#include <cmath>

namespace Urho3D
{

namespace Spriter
{

SpriterInstance::SpriterInstance(Component* owner, SpriterData* spriteData) :
    owner_(owner),
    spriterData_(spriteData),
    spatialInfo_(0.f, 0.f, 0.f, 1.f, 1.f)
{
}

SpriterInstance::~SpriterInstance()
{
    Clear();

    OnSetAnimation(nullptr);
    OnSetEntity(nullptr);
}

bool SpriterInstance::SetEntity(int index)
{
    if (!spriterData_)
        return false;

    if (index < (int) spriterData_->entities_.size())
    {
        OnSetEntity(spriterData_->entities_[index]);
        return true;
    }

    return false;
}

bool SpriterInstance::SetEntity(const ea::string& entityName)
{
    if (!spriterData_)
        return false;

    for (unsigned i = 0; i < spriterData_->entities_.size(); ++i)
    {
        if (spriterData_->entities_[i]->name_ == entityName)
        {
            OnSetEntity(spriterData_->entities_[i]);
            return true;
        }
    }

    return false;
}

bool SpriterInstance::SetAnimation(int index, LoopMode loopMode)
{
    if (!entity_)
        return false;

    if (index < (int) entity_->animations_.size())
    {
        OnSetAnimation(entity_->animations_[index], loopMode);
        return true;
    }

    return false;
}

bool SpriterInstance::SetAnimation(const ea::string& animationName, LoopMode loopMode)
{
    if (!entity_)
        return false;

    for (unsigned i = 0; i < entity_->animations_.size(); ++i)
    {
        if (entity_->animations_[i]->name_ == animationName)
        {
            OnSetAnimation(entity_->animations_[i], loopMode);
            return true;
        }
    }

    return false;
}

void SpriterInstance::setSpatialInfo(const SpatialInfo& spatialInfo)
{
    this->spatialInfo_ = spatialInfo;
}

void SpriterInstance::setSpatialInfo(float x, float y, float angle, float scaleX, float scaleY)
{
    spatialInfo_ = SpatialInfo(x, y, angle, scaleX, scaleY);
}

void SpriterInstance::Update(float deltaTime)
{
    if (!animation_)
        return;

    Clear();

    float lastTime = currentTime_;
    currentTime_ += deltaTime;
    bool sendFinishEvent = false;
    if (currentTime_ > animation_->length_)
    {
        if (looping_)
        {
            currentTime_ = Mod(currentTime_, animation_->length_);
            sendFinishEvent = true;
        }
        else
        {
            currentTime_ = animation_->length_;
            sendFinishEvent = lastTime != currentTime_;
        }
    }

    UpdateMainlineKey();
    UpdateTimelineKeys();

    // The event is the last step, a handler can destroy the owner and this instance.
    Node* senderNode = sendFinishEvent && owner_ ? owner_->GetNode() : nullptr;
    if (senderNode)
    {
        using namespace AnimationFinished;

        VariantMap& eventData = senderNode->GetEventDataMap();
        eventData[P_NODE] = senderNode;
        eventData[P_ANIMATION] = animation_;
        eventData[P_NAME] = animation_->name_;
        eventData[P_LOOPED] = looping_;

        senderNode->SendEvent(E_ANIMATIONFINISHED, eventData);
    }
}

void SpriterInstance::OnSetEntity(Entity* entity)
{
    if (entity == this->entity_)
        return;

    OnSetAnimation(nullptr);

    this->entity_ = entity;
}

void SpriterInstance::OnSetAnimation(Animation* animation, LoopMode loopMode)
{
    // The loop mode applies also when the animation stays the same.
    if (animation)
        looping_ = loopMode == Default ? animation->looping_ : loopMode == ForceLooped;

    if (animation == this->animation_)
        return;

    animation_ = animation;

    currentTime_ = 0.0f;
    Clear();
}

void SpriterInstance::UpdateTimelineKeys()
{
    for (unsigned i = 0; i < mainlineKey_->boneRefs_.size(); ++i)
    {
        Ref* ref = mainlineKey_->boneRefs_[i];
        auto* timelineKey = static_cast<BoneTimelineKey*>(GetTimelineKey(ref));
        if (ref->parent_ >= 0)
        {
            timelineKey->info_ = timelineKey->info_.UnmapFromParent(timelineKeys_[ref->parent_]->info_);
        }
        else
        {
            timelineKey->info_ = timelineKey->info_.UnmapFromParent(spatialInfo_);
        }
        timelineKeys_.push_back(timelineKey);
    }

    for (unsigned i = 0; i < mainlineKey_->objectRefs_.size(); ++i)
    {
        Ref* ref = mainlineKey_->objectRefs_[i];
        auto* timelineKey = static_cast<SpriteTimelineKey*>(GetTimelineKey(ref));

        if (ref->parent_ >= 0)
        {
            timelineKey->info_ = timelineKey->info_.UnmapFromParent(timelineKeys_[ref->parent_]->info_);
        }
        else
        {
            timelineKey->info_ = timelineKey->info_.UnmapFromParent(spatialInfo_);
        }

        timelineKey->zIndex_ = ref->zIndex_;

        timelineKeys_.push_back(timelineKey);
    }
}

void SpriterInstance::UpdateMainlineKey()
{
    const ea::vector<MainlineKey*>& mainlineKeys = animation_->mainlineKeys_;
    for (unsigned i = 0; i < mainlineKeys.size(); ++i)
    {
        if (mainlineKeys[i]->time_ <= currentTime_)
        {
            mainlineKey_ = mainlineKeys[i];
        }

        if (mainlineKeys[i]->time_ >= currentTime_)
        {
            break;
        }
    }

    if (!mainlineKey_)
    {
        mainlineKey_ = mainlineKeys[0];
    }
}

// Copy the source into the next free key of the pool.
template <class T>
static T* CopyToPool(ea::vector<ea::unique_ptr<T>>& pool, unsigned& size, const SpatialTimelineKey& source)
{
    if (size == pool.size())
        pool.push_back(ea::make_unique<T>(source.timeline_));

    T* key = pool[size++].get();
    *key = static_cast<const T&>(source);
    key->timeline_ = source.timeline_;
    return key;
}

SpatialTimelineKey* SpriterInstance::GetTimelineKey(Ref* ref)
{
    Timeline* timeline = animation_->timelines_[ref->timeline_];
    const SpatialTimelineKey& source = *timeline->keys_[ref->key_];
    SpatialTimelineKey* timelineKey = source.GetObjectType() == BONE
        ? static_cast<SpatialTimelineKey*>(CopyToPool(boneKeys_, numBoneKeys_, source))
        : CopyToPool(spriteKeys_, numSpriteKeys_, source);
    if (timeline->keys_.size() == 1 || timelineKey->curveType_ == INSTANT)
    {
        return timelineKey;
    }

    unsigned nextTimelineKeyIndex = ref->key_ + 1;
    if (nextTimelineKeyIndex >= timeline->keys_.size())
    {
        if (animation_->looping_)
        {
            nextTimelineKeyIndex = 0;
        }
        else
        {
            return timelineKey;
        }
    }

    TimelineKey* nextTimelineKey = timeline->keys_[nextTimelineKeyIndex];

    float nextTimelineKeyTime = nextTimelineKey->time_;
    if (nextTimelineKey->time_ < timelineKey->time_)
    {
        nextTimelineKeyTime += animation_->length_;
    }

    float t = timelineKey->GetTByCurveType(currentTime_, nextTimelineKeyTime);
    timelineKey->Interpolate(*nextTimelineKey, t);

    return timelineKey;
}

void SpriterInstance::Clear()
{
    mainlineKey_ = nullptr;
    timelineKeys_.clear();
    numBoneKeys_ = 0;
    numSpriteKeys_ = 0;
}

}

}
