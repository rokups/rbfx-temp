// Copyright (c) 2015 Xamarin Inc.
// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once

#include "Urho3D/Core/Context.h"
#include "Urho3D/Core/Object.h"

namespace Urho3D
{
namespace Actions
{
class ActionState;
class BaseAction;
class FiniteTimeAction;
} // namespace Actions

/// Action manager.
class URHO3D_API ActionManager
    : public Object
    , public ObjectReflectionRegistry
{
    URHO3D_OBJECT(ActionManager, Object)
private:
    struct HashElement
    {
        int ActionIndex {};
        ea::vector<SharedPtr<Actions::ActionState>> ActionStates;
        SharedPtr<Actions::ActionState> CurrentActionState;
        bool CurrentActionSalvaged {};
        bool CurrentActionCompleted {};
        WeakPtr<Object> Target;
    };

public:
    ActionManager(Context* context);

    ActionManager(Context* context, bool autoupdate);

    ~ActionManager() override;

    void CompleteAllActions();

    void CancelAllActions();

    void CompleteAllActionsOnTarget(Object* target);

    void CancelAllActionsFromTarget(Object* target);

    void CancelAction(Actions::ActionState* actionState);

    unsigned GetNumActions(Object* target) const;

    /// Pause or resume an action of this action manager.
    void SetActionPaused(Actions::ActionState* actionState, bool paused);

    /// Add action to the action manager. A paused action waits for SetActionPaused().
    Actions::ActionState* AddAction(Actions::BaseAction* action, Object* target, bool paused = false);

    void Update(float dt);

    Actions::FiniteTimeAction* GetEmptyAction();

private:
    void HandleUpdate(StringHash eventType, VariantMap& eventData);

    /// Remove all actions of the target from the map and return them, except for the action that runs now.
    ea::vector<SharedPtr<Actions::ActionState>> DetachActionStates(Object* target, bool complete);
    /// Run the action to its end.
    void CompleteAction(Actions::ActionState* actionState);

private:
    // Current target strong pointer to keep target alive while manager operates on actions.
    SharedPtr<Object> currentTarget_{};
    bool currentTargetSalvaged_{};
    ea::unordered_map<Object*, HashElement> targets_;
    ea::vector<Object*> tmpKeysArray_;
    SharedPtr<Actions::FiniteTimeAction> emptyAction_;
};

/// Register Particle Graph library objects.
void URHO3D_API RegisterActionLibrary(Context* context, ActionManager* manager);

} // namespace Urho3D
