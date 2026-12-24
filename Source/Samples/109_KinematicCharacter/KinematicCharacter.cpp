// Copyright (c) 2008-2020 the Urho3D project.
// Copyright (c) 2023-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include <Urho3D/Core/Context.h>
#include <Urho3D/Graphics/Animation.h>
#include <Urho3D/Graphics/AnimationController.h>
#include <Urho3D/Physics/PhysicsWorld.h>
#include <Urho3D/Physics/RigidBody.h>
#include <Urho3D/Physics/KinematicCharacterController.h>
#include <Urho3D/Scene/Scene.h>
#include <Urho3D/Resource/ResourceCache.h>
#include <Urho3D/Math/Ray.h>
#include <Urho3D/IO/Log.h>

#include "KinematicCharacter.h"

#include <Urho3D/DebugNew.h>

KinematicCharacter::KinematicCharacter(Context* context) :
    BaseClassName(context),
    onGround_(false),
    okToJump_(true),
    inAirTimer_(0.0f),
    curMoveDir_(Vector3::ZERO),
    isJumping_(false),
    jumpStarted_(false)
{
    // Only the physics update event is needed: unsubscribe from the rest for optimization
    SetUpdateEventMask(USE_FIXEDUPDATE);
}

void KinematicCharacter::RegisterObject(Context* context)
{
    context->AddFactoryReflection<KinematicCharacter>();

    // These macros register the class attributes to the Context for automatic load / save handling.
    // We specify the Default attribute mode which means it will be used both for saving into file, and network replication
    URHO3D_ACCESSOR_ATTRIBUTE("Controls Yaw", GetYaw, SetYaw, float, 0.0f, AM_DEFAULT);
    URHO3D_ACCESSOR_ATTRIBUTE("Controls Pitch", GetPitch, SetPitch, float, 0.0f, AM_DEFAULT);
    URHO3D_MIXED_ACCESSOR_ATTRIBUTE(
        "Input Map", GetInputMapAttr, SetInputMapAttr, ResourceRef, ResourceRef(InputMap::GetTypeStatic()), AM_DEFAULT);
    URHO3D_ATTRIBUTE("On Ground", bool, onGround_, false, AM_DEFAULT);
    URHO3D_ATTRIBUTE("OK To Jump", bool, okToJump_, true, AM_DEFAULT);
    URHO3D_ATTRIBUTE("In Air Timer", float, inAirTimer_, 0.0f, AM_DEFAULT);
}

void KinematicCharacter::DelayedStart()
{
    animController_ = node_->FindComponent<AnimationController>();
    kinematicController_ = node_->FindComponent<KinematicCharacterController>();
}

void KinematicCharacter::FixedUpdate(float timeStep)
{
    auto* cache = GetSubsystem<ResourceCache>();
    auto* runAnimation = cache->GetResource<Animation>("Models/Mutant/Mutant_Run.ani");
    auto* idleAnimation = cache->GetResource<Animation>("Models/Mutant/Mutant_Idle0.ani");
    auto* jumpAnimation = cache->GetResource<Animation>("Models/Mutant/Mutant_Jump1.ani");

    // Update the in air timer. Reset if grounded
    if (!onGround_)
        inAirTimer_ += timeStep;
    else
        inAirTimer_ = 0.0f;
    // When character has been in air less than 1/10 second, it's still interpreted as being on ground
    bool softGrounded = inAirTimer_ < INAIR_THRESHOLD_TIME;

    // Update movement & animation
    const Quaternion& rot = node_->GetRotation();
    Vector3 moveDir = GetVelocity();
    onGround_ = kinematicController_->OnGround();

    if (inputMap_->Evaluate("Crouch"))
    {
        kinematicController_->SetHeight(0.9f);
        kinematicController_->SetOffset(Vector3(0.0f, 0.45f, 0.0f));
    }
    else
    {
        kinematicController_->SetHeight(1.8f);
        kinematicController_->SetOffset(Vector3(0.0f, 0.9f, 0.0f));
    }

    // Normalize move vector so that diagonal strafing is not faster
    if (moveDir.LengthSquared() > 0.0f)
        moveDir.Normalize();

    // rotate movedir
    Vector3 velocity = rot * moveDir;
    if (onGround_)
    {
        curMoveDir_ = velocity;
    }
    else
    {   // In-air direction control is limited
        curMoveDir_ = curMoveDir_.Lerp(velocity, 0.03f);
    }

    kinematicController_->SetWalkIncrement(curMoveDir_ * (softGrounded ? MOVE_FORCE : INAIR_MOVE_FORCE));

    if (softGrounded)
    {
        if (isJumping_)
        {
            isJumping_ = false;
        }
        isJumping_ = false;
        // Jump. Must release jump control between jumps
        if (inputMap_->Evaluate("Jump"))
        {
            isJumping_ = true;
            if (okToJump_)
            {
                okToJump_ = false;
                jumpStarted_ = true;
                kinematicController_->Jump();
            }
        }
        else
        {
            okToJump_ = true;
        }
    }

    if (onGround_)
    {
        // Play walk animation if moving on ground, otherwise fade it out
        if ((softGrounded) && !moveDir.Equals(Vector3::ZERO))
        {
            animController_->PlayExistingExclusive(AnimationParameters{runAnimation}.Looped(), 0.2f);
        }
        else
        {
            animController_->PlayExistingExclusive(AnimationParameters{idleAnimation}.Looped(), 0.2f);
        }
    }
    else if (jumpStarted_)
    {
        animController_->PlayNewExclusive(AnimationParameters{jumpAnimation}.KeepOnCompletion(), 0.2f);
        jumpStarted_ = false;
    }
    else
    {
        const float maxDistance = 50.0f;
        const float segmentDistance = 10.01f;
        PhysicsRaycastResult result;
        GetScene()->GetComponent<PhysicsWorld>()->RaycastSingleSegmented(result, Ray(node_->GetPosition(), Vector3::DOWN),
                                                                         maxDistance, segmentDistance, 0xffff);
        if (result.body_ && result.distance_ > 0.7f )
        {
            animController_->PlayExistingExclusive(AnimationParameters{jumpAnimation}.KeepOnCompletion(), 0.2f);
        }
    }
}

void KinematicCharacter::SetInputMap(InputMap* inputMap)
{
    inputMap_ = inputMap;
}

void KinematicCharacter::SetInputMapAttr(const ResourceRef& value)
{
    auto* cache = GetSubsystem<ResourceCache>();
    SetInputMap(cache->GetResource<InputMap>(value.name_));
}

ResourceRef KinematicCharacter::GetInputMapAttr() const
{
    return GetResourceRef(inputMap_, InputMap::GetTypeStatic());
}
