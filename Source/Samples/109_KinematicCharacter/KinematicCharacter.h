// Copyright (c) 2008-2020 the Urho3D project.
// Copyright (c) 2023-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once

#include <Urho3D/Input/MoveAndOrbitComponent.h>
#include <Urho3D/Input/InputMap.h>

namespace Urho3D
{
class AnimationController;
class KinematicCharacterController;
}

using namespace Urho3D;

const float MOVE_FORCE = 0.2f;
const float INAIR_MOVE_FORCE = 0.2f;
const float INAIR_THRESHOLD_TIME = 0.1f;

//=============================================================================
//=============================================================================
/// Character component, responsible for physical movement according to controls, as well as animation.
class KinematicCharacter : public MoveAndOrbitComponent
{
    URHO3D_OBJECT(KinematicCharacter, MoveAndOrbitComponent);

public:
    /// Construct.
    explicit KinematicCharacter(Context* context);

    /// Register object factory and attributes.
    static void RegisterObject(Context* context);

    void DelayedStart() override;

    /// Handle physics world update. Called by LogicComponent base class.
    void FixedUpdate(float timeStep) override;
    /// Set input map.
    void SetInputMap(InputMap* inputMap);
    /// Return input map.
    InputMap* GetInputMap() const { return inputMap_; }
    /// Set input map attribute.
    void SetInputMapAttr(const ResourceRef& value);
    /// Return input map attribute.
    ResourceRef GetInputMapAttr() const;

protected:
    /// Grounded flag for movement.
    bool onGround_;
    /// Jump flag.
    bool okToJump_;
    /// In air timer. Due to possible physics inaccuracy, character can be off ground for max. 1/10 second and still be allowed to move.
    float inAirTimer_;

    // extra vars
    Vector3 curMoveDir_;
    bool isJumping_;
    bool jumpStarted_;

    WeakPtr<AnimationController> animController_;
    WeakPtr<KinematicCharacterController> kinematicController_;

    /// Input map.
    SharedPtr<InputMap> inputMap_;
};
