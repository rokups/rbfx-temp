// Copyright (c) 2015 Xamarin Inc.
// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "Urho3D/Actions/CallFunc.h"

#include "Urho3D/Core/Context.h"
#include "Urho3D/IO/ArchiveSerializationBasic.h"
#include "Urho3D/IO/ArchiveSerializationVariant.h"
#include "Urho3D/Actions/FiniteTimeActionState.h"

namespace Urho3D
{
namespace Actions
{

namespace
{
class CallFuncState : public FiniteTimeActionState
{
public:
    CallFuncState(CallFunc* action, Object* target)
        : FiniteTimeActionState(action, target)
    {
        callHandler_ = action->GetCallHandler();
    }

    void Update(float time) override
    {
        if (triggered_)
            return;
        triggered_ = true;
        if (callHandler_ && !callHandler_->IsExpired())
            callHandler_->Invoke(GetTarget());
    }

private:
    SharedPtr<ActionCallHandler> callHandler_;
    bool triggered_{};
};
} // namespace

/// Construct.
CallFunc::CallFunc(Context* context)
    : BaseClassName(context)
{
}

/// Set call handler
void CallFunc::SetCallHandler(ActionCallHandler* handler) { actionCallHandler_ = handler; }

/// Create reversed action.
SharedPtr<FiniteTimeAction> CallFunc::Reverse() const
{
    auto result = MakeShared<CallFunc>(context_);
    result->SetCallHandler(actionCallHandler_);
    return result;
}

/// Create new action state from the action.
SharedPtr<ActionState> CallFunc::StartAction(Object* target) { return MakeShared<CallFuncState>(this, target); }

namespace
{
class SendEventState : public FiniteTimeActionState
{
public:
    SendEventState(SendEvent* action, Object* target)
        : FiniteTimeActionState(action, target)
    {
        eventType_ = action->GetEventType();
        eventArgs_.insert(action->GetEventData().begin(), action->GetEventData().end());

    }

    void Update(float time) override
    {
        if (triggered_)
            return;
        triggered_ = true;
        GetTarget()->SendEvent(eventType_, eventArgs_);
    }

    StringHash eventType_;
    VariantMap eventArgs_;
    bool triggered_{};
};
} // namespace

/// Construct.
SendEvent::SendEvent(Context* context)
    : BaseClassName(context)
{
}

/// Create reversed action.
SharedPtr<FiniteTimeAction> SendEvent::Reverse() const
{
    auto result = MakeShared<SendEvent>(context_);
    result->SetEventType(eventType_);
    result->SetEventData(eventData_);
    return result;
}

/// Serialize content from/to archive. May throw ArchiveException.
void SendEvent::SerializeInBlock(Archive& archive)
{
    BaseClassName::SerializeInBlock(archive);
    SerializeOptionalValue(archive, "event", eventType_);
    SerializeOptionalValue(archive, "args", eventData_, EmptyObject{});
}

/// Create new action state from the action.
SharedPtr<ActionState> SendEvent::StartAction(Object* target) { return MakeShared<SendEventState>(this, target); }

} // namespace Actions
} // namespace Urho3D
