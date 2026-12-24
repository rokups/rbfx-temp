// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "Urho3D/Actions/Repeat.h"

#include "Urho3D/Actions/FiniteTimeActionState.h"
#include "Urho3D/IO/ArchiveSerializationBasic.h"

namespace Urho3D
{
namespace Actions
{
/// ------------------------------------------------------------
namespace
{
class RepeatState : public FiniteTimeActionState
{
    SharedPtr<FiniteTimeAction> innerAction_;
    SharedPtr<FiniteTimeActionState> innerState_;
    unsigned times_;
    unsigned total_;

public:
    RepeatState(Repeat* action, Object* target)
        : FiniteTimeActionState(action, target)
    {
        innerAction_ = action->GetInnerAction();
        times_ = action->GetTimes();

        innerState_ = StartAction(innerAction_, target);
        total_ = 0;
    }

    void Update(float time) override
    {
        if (times_ == 0)
            return;

        const float cycle = time * times_;
        while (total_ + 1 < times_ && cycle >= total_ + 1)
        {
            innerState_->Update(1.0f);
            innerState_->Stop();
            total_++;

            innerState_ = StartAction(innerAction_, GetOriginalTarget());
        }

        // An ease can move the time back, but a finished cycle does not run again.
        innerState_->Update(total_ > 0 ? Max(cycle - total_, 0.0f) : cycle);
    }

    void Step(float dt) override
    {
        if (IsInfinite())
            innerState_->Step(dt);
        else
            FiniteTimeActionState::Step(dt);
    }

    void Stop() override
    {
        innerState_->Stop();
        FiniteTimeActionState::Stop();
    }
};

} // namespace

/// Construct.
Repeat::Repeat(Context* context)
    : BaseClassName(context)
{
    innerAction_ = GetOrDefault(nullptr);
}
/// Get action duration.
float Repeat::GetDuration() const { return innerAction_->GetDuration() * times_; }

/// Set inner action.
void Repeat::SetInnerAction(FiniteTimeAction* action)
{
    innerAction_ = GetOrDefault(action);
    SetDuration(GetDuration());
}

/// Set number of repetitions.
void Repeat::SetTimes(unsigned times)
{
    times_ = times;
    SetDuration(GetDuration());
}

/// Create reversed action.
SharedPtr<FiniteTimeAction> Repeat::Reverse() const
{
    auto result = MakeShared<Repeat>(context_);
    result->SetTimes(times_);
    result->SetInnerAction(innerAction_->Reverse());
    return result;
}

/// Serialize content from/to archive. May throw ArchiveException.
void Repeat::SerializeInBlock(Archive& archive)
{
    // Skipping FiniteTimeAction::SerializeInBlock on purpose to skip duration serialization
    BaseAction::SerializeInBlock(archive);
    SerializeValue(archive, "innerAction", innerAction_);
    SerializeOptionalValue(archive, "times", times_, 1u);
}

/// Create new action state from the action.
SharedPtr<ActionState> Repeat::StartAction(Object* target) { return MakeShared<RepeatState>(this, target); }

/// ------------------------------------------------------------
namespace
{
class RepeatForeverState : public FiniteTimeActionState
{
    SharedPtr<FiniteTimeAction> innerAction_;
    SharedPtr<FiniteTimeActionState> innerState_;

public:
    RepeatForeverState(RepeatForever* action, Object* target)
        : FiniteTimeActionState(action, target)
    {
        innerAction_ = action->GetInnerAction();
        innerState_ = StartAction(innerAction_, target);
    }

    bool IsDone() const override { return false; }

    void Step(float dt) override
    {
        innerState_->Step(dt);
        while (innerState_->IsDone())
        {
            const float overshoot = innerState_->GetElapsed() - innerState_->GetDuration();
            innerState_->Stop();
            innerState_ = StartAction(innerAction_, GetOriginalTarget());
            innerState_->Step(0);
            // An instant action runs one time in each frame.
            if (innerState_->GetDuration() < M_LARGE_EPSILON)
                break;
            innerState_->Step(overshoot);
        }
    }

    void Stop() override
    {
        innerState_->Stop();
        FiniteTimeActionState::Stop();
    }
};

} // namespace

/// Construct.
RepeatForever::RepeatForever(Context* context)
    : BaseClassName(context)
{
    innerAction_ = GetOrDefault(nullptr);
}
/// Get action duration.
float RepeatForever::GetDuration() const { return ea::numeric_limits<float>::max(); }

/// Set inner action.
void RepeatForever::SetInnerAction(FiniteTimeAction* action) { innerAction_ = GetOrDefault(action); }

/// Create reversed action.
SharedPtr<FiniteTimeAction> RepeatForever::Reverse() const
{
    auto result = MakeShared<RepeatForever>(context_);
    result->SetInnerAction(innerAction_->Reverse());
    return result;
}

/// Serialize content from/to archive. May throw ArchiveException.
void RepeatForever::SerializeInBlock(Archive& archive)
{
    // Skipping FiniteTimeAction::SerializeInBlock on purpose to skip duration serialization
    BaseAction::SerializeInBlock(archive);
    SerializeValue(archive, "innerAction", innerAction_);
}

/// Create new action state from the action.
SharedPtr<ActionState> RepeatForever::StartAction(Object* target)
{
    return MakeShared<RepeatForeverState>(this, target);
}

} // namespace Actions
} // namespace Urho3D
