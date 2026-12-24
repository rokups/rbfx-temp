// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Physics/PhysicsEvents.h>
#include <Urho3D/Physics/TriggerAnimator.h>
#include <Urho3D/Scene/Scene.h>

namespace
{

class CountingTrigger : public TriggerAnimator
{
public:
    using TriggerAnimator::TriggerAnimator;

    void OnEnter() override { ++numEntered_; }
    void OnExit() override { ++numExited_; }

    unsigned numEntered_{};
    unsigned numExited_{};
};

void SendCollision(Node* trigger, Node* other, StringHash eventType)
{
    VariantMap eventData;
    eventData[NodeCollisionStart::P_OTHERNODE] = other;
    trigger->SendEvent(eventType, eventData);
}

} // namespace

TEST_CASE("Disabled trigger animator ignores collisions")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* node = scene->CreateChild("Trigger");
    Node* other = scene->CreateChild("Other");
    auto trigger = MakeShared<CountingTrigger>(context);
    node->AddComponent(trigger, 0);

    trigger->SetEnabled(false);
    SendCollision(node, other, E_NODECOLLISIONSTART);
    CHECK(trigger->numEntered_ == 0);

    trigger->SetEnabled(true);
    SendCollision(node, other, E_NODECOLLISIONSTART);
    SendCollision(node, other, E_NODECOLLISIONEND);
    CHECK(trigger->numEntered_ == 1);
    CHECK(trigger->numExited_ == 1);
}

TEST_CASE("Trigger animator exits when the other node is destroyed")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* node = scene->CreateChild("Trigger");
    Node* other = scene->CreateChild("Other");
    auto trigger = MakeShared<CountingTrigger>(context);
    node->AddComponent(trigger, 0);

    SendCollision(node, other, E_NODECOLLISIONSTART);
    other->Remove();
    scene->Update(0.1f);
    CHECK(trigger->numExited_ == 1);
}
