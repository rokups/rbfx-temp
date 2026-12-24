// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Actions/ActionSet.h>
#include <Urho3D/Actions/ActionBuilder.h>
#include <Urho3D/Actions/ActionState.h>
#include <Urho3D/Actions/Attribute.h>
#include <Urho3D/Actions/ShaderParameter.h>
#include <Urho3D/Math/EaseMath.h>
#include <Urho3D/Scene/Scene.h>
#include <Urho3D/Actions/ActionManager.h>
#include <Urho3D/Actions/Ease.h>
#include <Urho3D/Actions/Misc.h>
#include <Urho3D/Actions/Move.h>
#include <Urho3D/Actions/Parallel.h>
#include <Urho3D/Actions/Repeat.h>
#include <Urho3D/Actions/Sequence.h>
#include <Urho3D/IO/MemoryBuffer.h>
#include <Urho3D/Scene/Node.h>
#include <Urho3D/UI/UIElement.h>

using namespace Urho3D;

class CustomAttributeTestObject : public Serializable
{
    URHO3D_OBJECT(CustomAttributeTestObject, Serializable)
public:
    CustomAttributeTestObject(Context* c)
        : BaseClassName(c){}

    static void RegisterObject(Context* context)
    {
        context->AddFactoryReflection<CustomAttributeTestObject>();

        URHO3D_ATTRIBUTE("MoveVec3", Vector3, moveVec3_, Vector3::ZERO, AM_DEFAULT);
        URHO3D_ATTRIBUTE("MoveVec2", Vector2, moveVec2_, Vector2::ZERO, AM_DEFAULT);
        URHO3D_ATTRIBUTE("MoveIntVec3", IntVector3, moveIntVec3_, IntVector3::ZERO, AM_DEFAULT);
        URHO3D_ATTRIBUTE("MoveIntVec2", IntVector2, moveIntVec2_, IntVector2::ZERO, AM_DEFAULT);
        URHO3D_ATTRIBUTE("JumpVec3", Vector3, jumpVec3_, Vector3::ZERO, AM_DEFAULT);
        URHO3D_ATTRIBUTE("JumpVec2", Vector2, jumpVec2_, Vector2::ZERO, AM_DEFAULT);
        URHO3D_ATTRIBUTE("JumpIntVec3", IntVector3, jumpIntVec3_, IntVector3::ZERO, AM_DEFAULT);
        URHO3D_ATTRIBUTE("JumpIntVec2", IntVector2, jumpIntVec2_, IntVector2::ZERO, AM_DEFAULT);
        URHO3D_ATTRIBUTE("ScaleVec3", Vector3, scaleVec3_, Vector3::ONE, AM_DEFAULT);
        URHO3D_ATTRIBUTE("ScaleVec2", Vector2, scaleVec2_, Vector2::ONE, AM_DEFAULT);
        URHO3D_ATTRIBUTE("Rotate", Quaternion, rotate_, Quaternion::IDENTITY, AM_DEFAULT);
        URHO3D_ATTRIBUTE("Enable", bool, enable_, false, AM_DEFAULT);
        URHO3D_ATTRIBUTE("Disable", bool, disable_, false, AM_DEFAULT);
        URHO3D_ATTRIBUTE("Show", bool, show_, false, AM_DEFAULT);
        URHO3D_ATTRIBUTE("Hide", bool, hide_, false, AM_DEFAULT);
        URHO3D_ATTRIBUTE("Blink", bool, blink_, false, AM_DEFAULT);
    }

    Vector3 moveVec3_;
    Vector2 moveVec2_;
    IntVector3 moveIntVec3_;
    IntVector2 moveIntVec2_;
    Vector3 jumpVec3_;
    Vector2 jumpVec2_;
    IntVector3 jumpIntVec3_;
    IntVector2 jumpIntVec2_;
    Vector3 scaleVec3_{Vector3::ONE};
    Vector2 scaleVec2_{Vector2::ONE};
    Quaternion rotate_{Quaternion::IDENTITY};
    bool show_{false};
    bool hide_{true};
    bool enable_{false};
    bool disable_{true};
    bool blink_{false};
};

TEST_CASE("Custom attributes tweening")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    if (!context->IsReflected<CustomAttributeTestObject>())
        CustomAttributeTestObject::RegisterObject(context);
    auto actionManager = context->GetSubsystem<ActionManager>();
    auto obj = MakeShared<CustomAttributeTestObject>(context);

    ActionBuilder(context)
    .MoveBy(1.0f, Vector3(2, 0, 0), "MoveVec3")
        .Also(ActionBuilder(context).MoveBy(1.0f, Vector2(2, 0), "MoveVec2").Build())
        .Also(ActionBuilder(context).MoveBy(1.0f, Vector3(4.1f, 0), "MoveIntVec3").Build())
        .Also(ActionBuilder(context).MoveBy(1.0f, Vector2(4.1f, 0), "MoveIntVec2").Build())
        .Also(ActionBuilder(context).JumpBy(Vector3(2, 0, 0), "JumpVec3").Build())
        .Also(ActionBuilder(context).JumpBy(Vector2(2, 0), "JumpVec2").Build())
        .Also(ActionBuilder(context).JumpBy(Vector3(4.1f, 0), "JumpIntVec3").Build())
        .Also(ActionBuilder(context).JumpBy(Vector2(4.1f, 0), "JumpIntVec2").Build())
        .Also(ActionBuilder(context).ScaleBy(1.0f, Vector3(2, 1, 1), "ScaleVec3").Build())
        .Also(ActionBuilder(context).ScaleBy(1.0f, Vector2(2, 1), "ScaleVec2").Build())
        .Also(ActionBuilder(context).RotateBy(1.0f, Quaternion(90, Vector3::UP), "Rotate").Build())
        .Also(ActionBuilder(context).Enable("Enable").Build())
        .Also(ActionBuilder(context).Disable("Disable").Build())
        .Also(ActionBuilder(context).Show("Show").Build())
        .Also(ActionBuilder(context).Hide("Hide").Build())
        .Also(ActionBuilder(context).Blink(2.0, 1, "Blink").Build())
        .Run(actionManager, obj);

    actionManager->Update(0.0f);
    actionManager->Update(0.5f);

    CHECK(obj->moveVec3_.Equals(Vector3(1, 0, 0)));
    CHECK(obj->moveVec2_.Equals(Vector2(1, 0)));
    CHECK(obj->moveIntVec3_ == IntVector3(2, 0, 0));
    CHECK(obj->moveIntVec2_ == IntVector2(2, 0));
    CHECK(obj->jumpVec3_.Equals(Vector3(2, 0, 0)));
    CHECK(obj->jumpVec2_.Equals(Vector2(2, 0)));
    CHECK(obj->jumpIntVec3_ == IntVector3(4, 0, 0));
    CHECK(obj->jumpIntVec2_ == IntVector2(4, 0));
    CHECK(obj->scaleVec3_.Equals(Vector3(1.5f, 1, 1)));
    CHECK(obj->scaleVec2_.Equals(Vector2(1.5f, 1)));
    CHECK(obj->rotate_.Equals(Quaternion(90 / 2, Vector3::UP)));
    CHECK(obj->enable_ == true);
    CHECK(obj->disable_ == false);
    CHECK(obj->show_ == true);
    CHECK(obj->hide_ == false);
    CHECK(obj->blink_ == true);
}

TEST_CASE("BackIn tweening")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto actionManager = context->GetSubsystem<ActionManager>();

    auto backIn = ActionBuilder(context).MoveBy(1.0f, Vector3(1.0f, 0, 0)).BackIn().Build();
    auto node = MakeShared<Node>(context);
    auto* state = actionManager->AddAction(backIn, node);
    actionManager->Update(0.0f);

    actionManager->Update(0.2f);
    CHECK(Equals(BackIn(0.2f), node->GetPosition().x_));

    actionManager->Update(0.2f);
    CHECK(Equals(BackIn(0.4f), node->GetPosition().x_));

    actionManager->Update(0.8f);
    CHECK(Equals(BackIn(1.0f), node->GetPosition().x_));
}

TEST_CASE("MoveBy tweening")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto actionManager = context->GetSubsystem<ActionManager>();

    auto moveBy = ActionBuilder(context).MoveBy(2.0f, Vector3(10.0f, 0, 0)).Build();
    auto node = MakeShared<Node>(context);

    // Initial state - no actions added
    CHECK(0 == actionManager->GetNumActions(node));

    // Add action.
    auto* state = actionManager->AddAction(moveBy, node);
    CHECK(1 == actionManager->GetNumActions(node));

    // First tick doesn't move as it saves the start position
    actionManager->Update(0.5f);
    CHECK(node->GetPosition().Equals(Vector3::ZERO));

    // Next tick moves the node
    actionManager->Update(0.5f);
    CHECK(node->GetPosition().Equals(Vector3(2.5f, 0, 0)));

    // Advance beyond the end of animation.
    actionManager->Update(2.5f);
    CHECK(node->GetPosition().Equals(Vector3(10.0f, 0, 0)));
    CHECK(0 == actionManager->GetNumActions(node));
}

TEST_CASE("MoveBy2D tweening")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto actionManager = context->GetSubsystem<ActionManager>();

    auto moveBy = MakeShared<Actions::MoveBy>(context);
    moveBy->SetDuration(2.0f);
    moveBy->SetPositionDelta(Vector3(12, 0, 0));
    auto uiElement = MakeShared<UIElement>(context);

    // Initial state - no actions added
    CHECK(0 == actionManager->GetNumActions(uiElement));

    // Add action.
    auto* state = actionManager->AddAction(moveBy, uiElement);
    CHECK(1 == actionManager->GetNumActions(uiElement));

    // First tick doesn't move as it saves the start position
    actionManager->Update(0.5f);
    CHECK(uiElement->GetPosition() == IntVector2::ZERO);

    // Next tick moves the node
    actionManager->Update(0.5f);
    CHECK(uiElement->GetPosition() == IntVector2(3, 0));

    // Advance beyond the end of animation.
    actionManager->Update(2.5f);
    CHECK(uiElement->GetPosition() == IntVector2(12, 0));
    CHECK(0 == actionManager->GetNumActions(uiElement));
}

TEST_CASE("MoveTo tweening")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto actionManager = context->GetSubsystem<ActionManager>();

    auto moveBy = MakeShared<Actions::AttributeTo>(context);
    moveBy->SetDuration(2.0f);
    moveBy->SetAttributeName("Position");
    moveBy->SetTo(Vector3(10, 0, 0));
    auto node = MakeShared<Node>(context);

    // Initial state - no actions added
    CHECK(0 == actionManager->GetNumActions(node));

    // Add action.
    auto* state = actionManager->AddAction(moveBy, node);
    CHECK(1 == actionManager->GetNumActions(node));

    // First tick doesn't move as it saves the start position
    actionManager->Update(0.5f);
    CHECK(node->GetPosition().Equals(Vector3::ZERO));

    // Next tick moves the node
    actionManager->Update(0.5f);
    CHECK(node->GetPosition().Equals(Vector3(2.5f, 0, 0)));

    // Advance beyond the end of animation.
    actionManager->Update(2.5f);
    CHECK(node->GetPosition().Equals(Vector3(10.0f, 0, 0)));
    CHECK(0 == actionManager->GetNumActions(node));
}

TEST_CASE("MoveTo2D tweening")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto actionManager = context->GetSubsystem<ActionManager>();

    auto moveBy = MakeShared<Actions::AttributeTo>(context);
    moveBy->SetDuration(2.0f);
    moveBy->SetAttributeName("Position");
    moveBy->SetTo(IntVector2(12, 0));
    auto uiElement = MakeShared<UIElement>(context);

    // Initial state - no actions added
    CHECK(0 == actionManager->GetNumActions(uiElement));

    // Add action.
    auto* state = actionManager->AddAction(moveBy, uiElement);
    CHECK(1 == actionManager->GetNumActions(uiElement));

    // First tick doesn't move as it saves the start position
    actionManager->Update(0.5f);
    CHECK(uiElement->GetPosition() == IntVector2::ZERO);

    // Next tick moves the node
    actionManager->Update(0.5f);
    CHECK(uiElement->GetPosition() == IntVector2(3, 0));

    // Advance beyond the end of animation.
    actionManager->Update(2.5f);
    CHECK(uiElement->GetPosition() == IntVector2(12, 0));
    CHECK(0 == actionManager->GetNumActions(uiElement));
}

TEST_CASE("AttributeFromTo tweening")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto actionManager = context->GetSubsystem<ActionManager>();

    auto moveBy = MakeShared<Actions::AttributeFromTo>(context);
    moveBy->SetDuration(2.0f);
    moveBy->SetAttributeName("Color");
    moveBy->SetFrom(Color::BLACK);
    moveBy->SetTo(Color::WHITE);
    auto uiElement = MakeShared<UIElement>(context);

    // Initial state - no actions added
    CHECK(0 == actionManager->GetNumActions(uiElement));

    // Add action.
    auto* state = actionManager->AddAction(moveBy, uiElement);
    CHECK(1 == actionManager->GetNumActions(uiElement));

    // First tick doesn't move as it saves the start position
    actionManager->Update(0.5f);
    CHECK(uiElement->GetColorAttr() == Color::BLACK);

    // Next tick moves the node
    actionManager->Update(0.5f);
    CHECK(uiElement->GetColorAttr() == Color(0.25f, 0.25f, 0.25f, 1.0f));

    // Advance beyond the end of animation.
    actionManager->Update(2.5f);
    CHECK(0 == actionManager->GetNumActions(uiElement));
}


TEST_CASE("Simultanious *By tweening")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto actionManager = context->GetSubsystem<ActionManager>();
    auto movedNode = MakeShared<Node>(context);
    auto scaledNode = MakeShared<Node>(context);
    auto rotatedNode = MakeShared<Node>(context);
    rotatedNode->SetRotation(Quaternion(20, Vector3::RIGHT));
    ActionBuilder(context)
        .MoveBy(2.0f, Vector3(0, 0, 10))
        .Also(ActionBuilder(context).MoveBy(1.0f, Vector3(10, 0, 0)).Build())
        .Run(movedNode);
    ActionBuilder(context)
        .ScaleBy(2.0f, Vector3(1, 1, 10))
        .Also(ActionBuilder(context).ScaleBy(1.0f, Vector3(1, 1, 10)).Build())
        .Run(scaledNode);
    ActionBuilder(context)
        .RotateBy(2.0f, Quaternion(10, Vector3::UP))
        .Also(ActionBuilder(context).RotateBy(1.0f, Quaternion(10, Vector3::UP)).Build())
        .Run(rotatedNode);

    //Tick for 3 seconds
    for (int i=0; i<30; ++i)
        actionManager->Update(0.1f);

    //CHECK(Quaternion(Vector3(10, 20, 0)).Equals(Quaternion(20, Vector3::UP) * Quaternion(10, Vector3::RIGHT)));

    CHECK(movedNode->GetPosition().Equals(Vector3(10,0,10)));
    CHECK(scaledNode->GetScale().Equals(Vector3(1, 1, 100), 1e-4f));
    CHECK(rotatedNode->GetRotation().Equals(Quaternion(20, Vector3::RIGHT) * Quaternion(20, Vector3::UP)));
}

TEST_CASE("Repeat MoveBy")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto actionManager = context->GetSubsystem<ActionManager>();
    auto movedNode = MakeShared<Node>(context);
    ActionBuilder(context)
        .MoveBy(1.0f, Vector3(0, 0, 10))
        .Repeat(2)
        .Run(movedNode);

    // Tick for 3 seconds
    for (int i = 0; i < 30; ++i)
        actionManager->Update(0.1f);

    CHECK(movedNode->GetPosition().Equals(Vector3(0, 0, 20)));
}

TEST_CASE("Repeat JumpBy")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto actionManager = context->GetSubsystem<ActionManager>();
    const auto movedNode = MakeShared<Node>(context);
    ActionBuilder(context).JumpBy(Vector3(0, 0, 10)).Repeat(2).Run(movedNode);

    // Tick for 3 seconds
    for (int i = 0; i < 30; ++i)
        actionManager->Update(0.1f);

    CHECK(movedNode->GetPosition().Equals(Vector3(0, 0, 20)));
}

TEST_CASE("RotateAround action")
{
    Vector3 pos{3, 2, 0};
    Quaternion rot{15, Vector3(1,0,0)};
    Vector3 pivot{1, -2, 0};
    Quaternion delta{75.0f, Vector3(0, 2, 3)};

    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto actionManager = context->GetSubsystem<ActionManager>();
    auto movedNode = MakeShared<Node>(context);
    movedNode->SetPosition(pos);
    movedNode->SetRotation(rot);
    auto expectedNode = MakeShared<Node>(context);
    expectedNode->SetPosition(pos);
    expectedNode->SetRotation(rot);

    //expectedNode->RotateAround(pivot, delta, TS_WORLD);
    expectedNode->RotateAround(pivot, delta, TS_PARENT);
    ActionBuilder(context).RotateAround(2.0f, pivot, delta).Run(movedNode);
    // Tick for 2.5 seconds
    for (int i = 0; i < 5; ++i)
        actionManager->Update(0.5f);

    CHECK(movedNode->GetRotation().Equals(expectedNode->GetRotation()));
    CHECK(movedNode->GetPosition().Equals(expectedNode->GetPosition()));
}

TEST_CASE("RemoveSelf action deletes node")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto actionManager = context->GetSubsystem<ActionManager>();

    auto scene = MakeShared<Scene>(context);
    WeakPtr<Node> weakNode = WeakPtr<Node>(scene->CreateChild("", false));

    auto action = ActionBuilder(context).RemoveSelf().DelayTime(10).Build();
    actionManager->AddAction(action, weakNode);

    // Tick the manager. It should trigger RemoveSelf and remove the node.
    actionManager->Update(0.5f);
    CHECK(0 == scene->GetNumChildren());
    CHECK(weakNode.Expired());
}

TEST_CASE("ShaderParameterFromTo tweening")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto actionManager = context->GetSubsystem<ActionManager>();

    auto shaderParameterFromTo = MakeShared<Actions::ShaderParameterFromTo>(context);
    shaderParameterFromTo->SetDuration(2.0f);
    shaderParameterFromTo->SetName("MatDiffColor");
    shaderParameterFromTo->SetFrom(Color::BLACK);
    shaderParameterFromTo->SetTo(Color::WHITE);
    auto material = MakeShared<Material>(context);

    // Initial state - no actions added
    CHECK(0 == actionManager->GetNumActions(material));

    // Add action.
    auto* state = actionManager->AddAction(shaderParameterFromTo, material);
    CHECK(1 == actionManager->GetNumActions(material));

    // First tick doesn't move as it saves the start position
    actionManager->Update(0.5f);
    CHECK(material->GetShaderParameter("MatDiffColor") == Color::BLACK);

    // Next tick moves the node
    actionManager->Update(0.5f);
    CHECK(material->GetShaderParameter("MatDiffColor") == Color(0.25f, 0.25f, 0.25f, 1.0f));

    // Advance beyond the end of animation.
    actionManager->Update(2.5f);
    CHECK(0 == actionManager->GetNumActions(material));
}

namespace
{
/// Counts the calls and runs a function on each call.
class ActionCallback : public Object
{
    URHO3D_OBJECT(ActionCallback, Object)
public:
    using Object::Object;

    void Handle(Object* target)
    {
        ++calls_;
        if (function_)
            function_(target);
    }

    SharedPtr<Actions::FiniteTimeAction> MakeAction()
    {
        return ActionBuilder(context_).CallFunc<ActionCallback>(this, &ActionCallback::Handle).Build();
    }

    ea::function<void(Object*)> function_;
    unsigned calls_{};
};

class CallReceiver : public Object
{
    URHO3D_OBJECT(CallReceiver, Object)
public:
    CallReceiver(Context* context)
        : BaseClassName(context)
    {
    }

    void Handle(Object* target) { target_ = target; }

    Object* target_{nullptr};
};
} // namespace

TEST_CASE("SendEvent action")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto actionManager = context->GetSubsystem<ActionManager>();

    StringVariantMap data;
    data["A"] = "B";
    const auto action = ActionBuilder(context).SendEvent("Event", data).Build();

    const auto target = MakeShared<CallReceiver>(context);

    ea::string res;
    target->SubscribeToEvent(target, "Event", [&res](VariantMap& args) { res = args["A"].GetString(); });

    actionManager->AddAction(action, target);
    actionManager->Update(0.1f);

    CHECK(res == "B");
}

TEST_CASE("CallFunc action")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto actionManager = context->GetSubsystem<ActionManager>();
    const auto target = MakeShared<CallReceiver>(context);

    CallReceiver r(context);
    const auto action = ActionBuilder(context).CallFunc<CallReceiver>(&r, &CallReceiver::Handle).Build();

    actionManager->AddAction(action, target);
    actionManager->Update(0.1f);

    CHECK(r.target_ == target);
}

TEST_CASE("Serialize Action")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto action = MakeShared<ActionSet>(context);
    SharedPtr<Actions::BaseAction> innerAction = ActionBuilder(context).MoveBy(2.0f, Vector3(1, 2, 3)).Build();
    action->SetDefaultAction(innerAction);

    VectorBuffer buf;
    action->Save(buf);
    // ea::string xml((char*)buf.GetData(), (char*)buf.GetData() + buf.GetPosition());

    buf.Seek(0);
    auto action2 = MakeShared<ActionSet>(context);
    action2->Load(buf);

    CHECK(action->GetDefaultAction()->GetType() == action2->GetDefaultAction()->GetType());
    auto expected = static_cast<Actions::MoveBy*>(action->GetDefaultAction());
    auto actual = static_cast<Actions::MoveBy*>(action2->GetDefaultAction());
    CHECK(Equals(expected->GetDuration(), actual->GetDuration()));
    CHECK(expected->GetPositionDelta().Equals(actual->GetPositionDelta()));
}

TEST_CASE("Cancel Action")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto actionManager = context->GetSubsystem<ActionManager>();
    const auto target = MakeShared<Node>(context);

    SharedPtr<Actions::BaseAction> action = ActionBuilder(context).MoveBy(2.0f, Vector3(10, 0, 0)).Build();
    actionManager->AddAction(action, target);
    actionManager->Update(0.0f);
    actionManager->CancelAllActions();
    CHECK(actionManager->GetNumActions(target) == 0);
    actionManager->Update(1.0f);

    CHECK(target->GetPosition() == Vector3::ZERO);
}

TEST_CASE("Complete Action")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto actionManager = context->GetSubsystem<ActionManager>();
    const auto target = MakeShared<Node>(context);

    SharedPtr<Actions::BaseAction> action = ActionBuilder(context).MoveBy(2.0f, Vector3(10, 0, 0)).Build();
    actionManager->AddAction(action, target);
    actionManager->CompleteAllActions();

    CHECK(target->GetPosition() == Vector3(10,0,0));
}

TEST_CASE("Complete composite Action")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto actionManager = context->GetSubsystem<ActionManager>();
    const auto target = MakeShared<Node>(context);

    SharedPtr<Actions::BaseAction> action = ActionBuilder(context)
        .MoveBy(2.0f, Vector3(10, 0, 0))
        .MoveBy(2.0f, Vector3(00, 10, 0))
        .Build();
    actionManager->AddAction(action, target);
    actionManager->CompleteAllActions();

    CHECK(target->GetPosition() == Vector3(10, 10, 0));
}

TEST_CASE("Complete infinite Action")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto actionManager = context->GetSubsystem<ActionManager>();
    const auto target = MakeShared<Node>(context);

    SharedPtr<Actions::BaseAction> action = ActionBuilder(context).MoveBy(2.0f, Vector3(10, 0, 0)).RepeatForever().Build();
    actionManager->AddAction(action, target);
    actionManager->CompleteAllActions();

    CHECK(0 == actionManager->GetNumActions(target));
}

TEST_CASE("RepeatForever runs inside other actions")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto actionManager = MakeShared<ActionManager>(context, false);

    const auto moveForever = [&](const Vector3& delta)
    { return ActionBuilder(context).MoveBy(1.0f, delta).RepeatForever().Build(); };
    const auto run = [&](const SharedPtr<Actions::FiniteTimeAction>& action)
    {
        const auto node = MakeShared<Node>(context);
        actionManager->AddAction(action, node);
        actionManager->Update(0.0f);
        for (int i = 0; i < 10; ++i)
            actionManager->Update(0.25f);
        CHECK(actionManager->GetNumActions(node) == 1);
        return node->GetPosition();
    };

    const Vector3 x{4, 0, 0};
    const Vector3 y{0, 4, 0};
    const auto parallel = ActionBuilder(context).Then(moveForever(x)).Also(moveForever(y)).Build();
    CHECK(run(parallel).Equals(Vector3(10, 10, 0)));
    CHECK(run(ActionBuilder(context).MoveBy(1.0f, y).Also(moveForever(x)).Build()).Equals(Vector3(10, 4, 0)));
    CHECK(run(ActionBuilder(context).Then(moveForever(x)).Repeat(2).Build()).Equals(Vector3(10, 0, 0)));
    CHECK(run(ActionBuilder(context).Then(moveForever(x)).SineIn().Build()).Equals(Vector3(10, 0, 0)));
    CHECK(run(ActionBuilder(context).MoveBy(1.0f, y).Then(moveForever(x)).Build()).Equals(Vector3(6, 4, 0)));
    CHECK(run(ActionBuilder(context).DelayTime(1.0f).Then(parallel).Build()).Equals(Vector3(6, 6, 0)));
}

TEST_CASE("Repeat finishes after the given number of cycles")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto actionManager = MakeShared<ActionManager>(context, false);
    const auto action = ActionBuilder(context).MoveBy(1.0f, Vector3(10, 0, 0)).Repeat(3).Build();

    for (const float timeStep : {0.25f, 0.3f, 1.0f, 1.7f, 10.0f})
    {
        const auto node = MakeShared<Node>(context);
        actionManager->AddAction(action, node);
        actionManager->Update(0.0f);
        for (float time = 0.0f; time < 3.1f; time += timeStep)
            actionManager->Update(timeStep);
        CHECK(node->GetPosition().Equals(Vector3(30, 0, 0), 0.0001f));
        CHECK(actionManager->GetNumActions(node) == 0);
    }

    // The action after Repeat starts on time.
    const auto node = MakeShared<Node>(context);
    ActionBuilder(context).Then(action).MoveBy(1.0f, Vector3(0, 10, 0)).Run(actionManager, node);
    actionManager->Update(0.0f);
    actionManager->Update(3.5f);
    CHECK(node->GetPosition().Equals(Vector3(30, 5, 0), 0.0001f));
}

namespace
{

/// Save the action to a file and load it again.
template <class T> SharedPtr<T> SaveAndLoadAction(T* action)
{
    const auto source = MakeShared<ActionSet>(action->GetContext());
    source->SetDefaultAction(action);
    VectorBuffer buffer;
    source->Save(buffer);
    buffer.Seek(0);

    const auto result = MakeShared<ActionSet>(action->GetContext());
    REQUIRE(result->Load(buffer));
    auto* loadedAction = dynamic_cast<T*>(result->GetDefaultAction());
    REQUIRE(loadedAction);
    return SharedPtr<T>(loadedAction);
}

} // namespace

TEST_CASE("Repeat count is serialized")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto action = MakeShared<Actions::Repeat>(context);
    CHECK(action->GetTimes() == 1);
    action->SetInnerAction(ActionBuilder(context).MoveBy(2.0f, Vector3(1, 2, 3)).Build());
    action->SetTimes(5);
    const auto loadedAction = SaveAndLoadAction(action.Get());
    CHECK(loadedAction->GetTimes() == 5);
    CHECK(loadedAction->GetDuration() == 10.0f);

    // Old files do not have the count.
    const ea::string oldFile = R"(<actions><default type="Repeat"><args><innerAction type="MoveBy"/></args></default></actions>)";
    MemoryBuffer buffer(oldFile);
    const auto actionSet = MakeShared<ActionSet>(context);
    REQUIRE(actionSet->Load(buffer));
    const auto oldAction = dynamic_cast<Actions::Repeat*>(actionSet->GetDefaultAction());
    REQUIRE(oldAction);
    CHECK(oldAction->GetTimes() == 1);
}

TEST_CASE("Parallel action list can grow and shrink")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto* emptyAction = context->GetSubsystem<ActionManager>()->GetEmptyAction();
    const auto first = ActionBuilder(context).DelayTime(1.0f).Build();
    const auto second = ActionBuilder(context).DelayTime(2.0f).Build();

    const auto parallel = MakeShared<Actions::Parallel>(context);
    parallel->SetAction(5, first);
    REQUIRE(parallel->GetNumActions() == 6);
    CHECK(parallel->GetAction(0) == emptyAction);
    CHECK(parallel->GetAction(4) == emptyAction);
    CHECK(parallel->GetAction(5) == first);

    parallel->SetAction(0, second);
    CHECK(parallel->GetNumActions() == 6);
    CHECK(parallel->GetAction(0) == second);
    CHECK(parallel->GetDuration() == 2.0f);

    parallel->SetNumActions(8);
    CHECK(parallel->GetNumActions() == 8);
    CHECK(parallel->GetAction(7) == emptyAction);
    parallel->SetNumActions(1);
    CHECK(parallel->GetNumActions() == 1);
    CHECK(parallel->GetAction(0) == second);
}

TEST_CASE("Composite actions accept an inner action that cannot run")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto actionManager = MakeShared<ActionManager>(context, false);

    const auto failed = ActionBuilder(context).MoveBy(1.0f, Vector3::ONE, "No Such Attribute").Build();
    const auto irreversible = ActionBuilder(context).DelayTime(1.0f).Build()->Reverse();
    for (const auto& inner : {failed, irreversible})
    {
        const auto node = MakeShared<Node>(context);
        const auto move = ActionBuilder(context).MoveBy(1.0f, Vector3(10, 0, 0)).Build();
        ActionBuilder(context).Then(inner).Then(move).Run(actionManager, node);
        ActionBuilder(context).Then(inner).Repeat(2).Run(actionManager, node);
        ActionBuilder(context).Then(inner).RepeatForever().Run(actionManager, node);
        ActionBuilder(context).Then(inner).Also(inner).Run(actionManager, node);
        ActionBuilder(context).Then(inner).SineIn().Run(actionManager, node);
        actionManager->Update(0.0f);
        for (int i = 0; i < 5; ++i)
            actionManager->Update(0.5f);
        CHECK(node->GetPosition().Equals(Vector3(10, 0, 0)));
        CHECK(actionManager->GetNumActions(node) == 1);
    }
}

TEST_CASE("Reversed actions keep the attribute name")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    if (!context->IsReflected<CustomAttributeTestObject>())
        CustomAttributeTestObject::RegisterObject(context);
    const auto actionManager = MakeShared<ActionManager>(context, false);
    const auto object = MakeShared<CustomAttributeTestObject>(context);

    const auto runReversed = [&](ActionBuilder& builder)
    {
        actionManager->AddAction(builder.Build()->Reverse(), object);
        actionManager->Update(0.0f);
        actionManager->Update(2.0f);
        CHECK(actionManager->GetNumActions(object) == 0);
    };

    runReversed(ActionBuilder(context).MoveBy(1.0f, Vector3(1, 2, 3), "MoveVec3"));
    CHECK(object->moveVec3_.Equals(Vector3(-1, -2, -3)));
    runReversed(ActionBuilder(context).MoveByQuadratic(1.0f, Vector3::ZERO, Vector3(-1, -2, -3), "MoveVec3"));
    CHECK(object->moveVec3_.Equals(Vector3::ZERO));
    runReversed(ActionBuilder(context).JumpBy(Vector3(1, 2, 3), "JumpVec3"));
    CHECK(object->jumpVec3_.Equals(Vector3(-1, -2, -3)));
    runReversed(ActionBuilder(context).ScaleBy(1.0f, Vector3(2, 4, 8), "ScaleVec3"));
    CHECK(object->scaleVec3_.Equals(Vector3(0.5f, 0.25f, 0.125f)));
    runReversed(ActionBuilder(context).RotateBy(1.0f, Quaternion(90, Vector3::UP), "Rotate"));
    CHECK(object->rotate_.Equals(Quaternion(-90, Vector3::UP)));
}

TEST_CASE("ScaleBy has its own type")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto action = ActionBuilder(context).ScaleBy(1.0f, Vector3(2, 2, 2)).Build();
    CHECK(action->GetTypeName() == "ScaleBy");
    CHECK_FALSE(action->IsInstanceOf<Actions::MoveBy>());
}

TEST_CASE("All serializable actions can be loaded")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto scaleBy = MakeShared<Actions::ScaleBy>(context);
    scaleBy->SetAttributeName("Scale");
    scaleBy->SetScaleDelta({1, 2, 3});
    CHECK(SaveAndLoadAction(scaleBy.Get())->GetScaleDelta() == Vector3(1, 2, 3));

    const auto delayTime = MakeShared<Actions::DelayTime>(context);
    delayTime->SetDuration(3.0f);
    CHECK(SaveAndLoadAction(delayTime.Get())->GetDuration() == 3.0f);

    const auto blink = MakeShared<Actions::Blink>(context);
    blink->SetNumOfBlinks(4);
    CHECK(SaveAndLoadAction(blink.Get())->GetNumOfBlinks() == 4);

    const auto sendEvent = MakeShared<Actions::SendEvent>(context);
    sendEvent->SetEventType("Event");
    sendEvent->SetEventData({{"A", 5}});
    const auto loadedSendEvent = SaveAndLoadAction(sendEvent.Get());
    CHECK(loadedSendEvent->GetEventType() == "Event");
    CHECK(loadedSendEvent->GetEventData() == sendEvent->GetEventData());

    const auto shaderParameterTo = MakeShared<Actions::ShaderParameterTo>(context);
    shaderParameterTo->SetName("MatDiffColor");
    shaderParameterTo->SetTo(Color::RED);
    const auto loadedShaderParameterTo = SaveAndLoadAction(shaderParameterTo.Get());
    CHECK(loadedShaderParameterTo->GetName() == "MatDiffColor");
    CHECK(loadedShaderParameterTo->GetTo() == Color::RED);

    const auto moveByQuadratic = MakeShared<Actions::MoveByQuadratic>(context);
    moveByQuadratic->SetDuration(3.0f);
    moveByQuadratic->SetPositionDelta({1, 2, 3});
    moveByQuadratic->SetControlDelta({4, 5, 6});
    const auto loadedMoveByQuadratic = SaveAndLoadAction(moveByQuadratic.Get());
    CHECK(loadedMoveByQuadratic->GetDuration() == 3.0f);
    CHECK(loadedMoveByQuadratic->GetPositionDelta() == Vector3(1, 2, 3));
    CHECK(loadedMoveByQuadratic->GetControlDelta() == Vector3(4, 5, 6));

    const auto jumpBy = MakeShared<Actions::JumpBy>(context);
    jumpBy->SetPositionDelta({1, 2, 3});
    CHECK(SaveAndLoadAction(jumpBy.Get())->GetPositionDelta() == Vector3(1, 2, 3));

    const Quaternion rotation{0.0f, 1.0f, 0.0f, 0.0f};
    const auto rotateBy = MakeShared<Actions::RotateBy>(context);
    rotateBy->SetRotationDelta(rotation);
    CHECK(SaveAndLoadAction(rotateBy.Get())->GetRotationDelta() == rotation);

    const auto rotateAround = MakeShared<Actions::RotateAround>(context);
    rotateAround->SetRotationDelta(rotation);
    rotateAround->SetPivot({1, 2, 3});
    const auto loadedRotateAround = SaveAndLoadAction(rotateAround.Get());
    CHECK(loadedRotateAround->GetRotationDelta() == rotation);
    CHECK(loadedRotateAround->GetPivot() == Vector3(1, 2, 3));

    const auto attributeTo = MakeShared<Actions::AttributeTo>(context);
    attributeTo->SetAttributeName("Position");
    attributeTo->SetTo(Vector3(1, 2, 3));
    const auto loadedAttributeTo = SaveAndLoadAction(attributeTo.Get());
    CHECK(loadedAttributeTo->GetAttributeName() == "Position");
    CHECK(loadedAttributeTo->GetTo() == Vector3(1, 2, 3));

    const auto attributeFromTo = MakeShared<Actions::AttributeFromTo>(context);
    attributeFromTo->SetFrom(1.0f);
    attributeFromTo->SetTo(2.0f);
    const auto loadedAttributeFromTo = SaveAndLoadAction(attributeFromTo.Get());
    CHECK(loadedAttributeFromTo->GetFrom() == 1.0f);
    CHECK(loadedAttributeFromTo->GetTo() == 2.0f);

    const auto shaderParameterFromTo = MakeShared<Actions::ShaderParameterFromTo>(context);
    shaderParameterFromTo->SetFrom(1.0f);
    shaderParameterFromTo->SetTo(2.0f);
    const auto loadedShaderParameterFromTo = SaveAndLoadAction(shaderParameterFromTo.Get());
    CHECK(loadedShaderParameterFromTo->GetFrom() == 1.0f);
    CHECK(loadedShaderParameterFromTo->GetTo() == 2.0f);

    const auto ease = MakeShared<Actions::EaseElasticIn>(context);
    ease->SetInnerAction(jumpBy);
    ease->SetPeriod(0.5f);
    const auto loadedEase = SaveAndLoadAction(ease.Get());
    CHECK(loadedEase->GetInnerAction()->GetType() == Actions::JumpBy::GetTypeStatic());
    CHECK(loadedEase->GetPeriod() == 0.5f);

    const auto repeatForever = MakeShared<Actions::RepeatForever>(context);
    repeatForever->SetInnerAction(jumpBy);
    CHECK(SaveAndLoadAction(repeatForever.Get())->GetInnerAction()->GetType() == Actions::JumpBy::GetTypeStatic());

    const auto sequence = MakeShared<Actions::Sequence>(context);
    sequence->SetFirstAction(jumpBy);
    sequence->SetSecondAction(rotateBy);
    const auto loadedSequence = SaveAndLoadAction(sequence.Get());
    CHECK(loadedSequence->GetFirstAction()->GetType() == Actions::JumpBy::GetTypeStatic());
    CHECK(loadedSequence->GetSecondAction()->GetType() == Actions::RotateBy::GetTypeStatic());

    const auto parallel = MakeShared<Actions::Parallel>(context);
    parallel->SetNumActions(2);
    parallel->SetAction(0, jumpBy);
    parallel->SetAction(1, rotateBy);
    const auto loadedParallel = SaveAndLoadAction(parallel.Get());
    REQUIRE(loadedParallel->GetNumActions() == 2);
    CHECK(loadedParallel->GetAction(0)->GetType() == Actions::JumpBy::GetTypeStatic());
    CHECK(loadedParallel->GetAction(1)->GetType() == Actions::RotateBy::GetTypeStatic());

    SaveAndLoadAction(MakeShared<Actions::Show>(context).Get());
    SaveAndLoadAction(MakeShared<Actions::Hide>(context).Get());
    SaveAndLoadAction(MakeShared<Actions::Enable>(context).Get());
    SaveAndLoadAction(MakeShared<Actions::Disable>(context).Get());
    SaveAndLoadAction(MakeShared<Actions::RemoveSelf>(context).Get());
    SaveAndLoadAction(MakeShared<Actions::ActionInstant>(context).Get());
}

TEST_CASE("Callbacks can change the actions while actions complete")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto actionManager = MakeShared<ActionManager>(context, false);
    const auto callback = MakeShared<ActionCallback>(context);
    const auto later = MakeShared<ActionCallback>(context);
    auto node = MakeShared<Node>(context);
    ea::vector<SharedPtr<Node>> otherNodes;

    SECTION("Add actions to the same target and to new targets")
    {
        callback->function_ = [&](Object* target)
        {
            for (int i = 0; i < 100; ++i)
            {
                actionManager->AddAction(ActionBuilder(context).DelayTime(1.0f).Build(), target);
                otherNodes.push_back(MakeShared<Node>(context));
                actionManager->AddAction(ActionBuilder(context).DelayTime(1.0f).Build(), otherNodes.back());
            }
        };
        actionManager->AddAction(callback->MakeAction(), node);
        actionManager->AddAction(later->MakeAction(), node);
        actionManager->CompleteAllActions();
        CHECK(callback->calls_ == 1);
        CHECK(later->calls_ == 1);
        CHECK(actionManager->GetNumActions(node) == 100);
        CHECK(actionManager->GetNumActions(otherNodes.back()) == 1);
    }

    SECTION("Cancel and complete again")
    {
        callback->function_ = [&](Object* target)
        {
            actionManager->CompleteAllActions();
            actionManager->CancelAllActions();
        };
        actionManager->AddAction(callback->MakeAction(), node);
        actionManager->AddAction(later->MakeAction(), node);
        actionManager->CompleteAllActions();
        CHECK(callback->calls_ == 1);
        CHECK(later->calls_ == 1);
        CHECK(actionManager->GetNumActions(node) == 0);
    }

    SECTION("Release the target")
    {
        const WeakPtr<Node> weakNode{node};
        callback->function_ = [&](Object* target) { node = nullptr; };
        const auto move = ActionBuilder(context).MoveBy(1.0f, Vector3::ONE).Build();
        ActionBuilder(context).Then(callback->MakeAction()).Then(move).Run(actionManager, node);
        actionManager->CompleteAllActions();
        CHECK(callback->calls_ == 1);
        CHECK(weakNode.Expired());
        actionManager->Update(0.1f);
    }

    SECTION("Complete the running action")
    {
        callback->function_ = [&](Object* target) { actionManager->CompleteAllActionsOnTarget(target); };
        const auto move = ActionBuilder(context).MoveBy(1.0f, Vector3::ONE).Build();
        ActionBuilder(context).Then(callback->MakeAction()).Then(move).Repeat(3).Run(actionManager, node);
        actionManager->AddAction(later->MakeAction(), node);
        actionManager->Update(0.1f);
        CHECK(callback->calls_ == 3);
        CHECK(later->calls_ == 1);
        CHECK(node->GetPosition().Equals(Vector3(3, 3, 3)));
        CHECK(actionManager->GetNumActions(node) == 0);
    }

    SECTION("The target is dead")
    {
        ActionBuilder(context).MoveBy(1.0f, Vector3::ONE).Run(actionManager, node);
        node = nullptr;
        actionManager->CompleteAllActions();
    }
}

TEST_CASE("CallFunc and SendEvent run one time in each cycle")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto actionManager = MakeShared<ActionManager>(context, false);
    const auto callback = MakeShared<ActionCallback>(context);
    const auto node = MakeShared<Node>(context);
    unsigned events = 0;
    callback->SubscribeToEvent(node, "Event", [&](VariantMap&) { ++events; });

    const auto call = ActionBuilder(context).Then(callback->MakeAction()).SendEvent("Event", {}).Build();
    const auto move = [&] { return ActionBuilder(context).MoveBy(1.0f, Vector3(10, 0, 0)).Build(); };
    const auto builder = [&] { return ActionBuilder(context); };

    const auto parallel = builder().Then(move()).Also(call).Build();
    const auto first = builder().Then(call).Then(move()).Build();
    const auto last = builder().Then(move()).Then(call).Build();
    const auto middle = builder().Then(move()).Then(call).Then(move()).Build();
    const auto longParallel = builder().Then(last).Also(builder().DelayTime(3.0f).Build()).Build();

    const ea::pair<SharedPtr<Actions::FiniteTimeAction>, float> actions[] = {
        {call, 0.0f}, {parallel, 10.0f}, {first, 10.0f}, {last, 10.0f}, {middle, 20.0f}, {longParallel, 10.0f}};
    for (const float timeStep : {0.01f, 0.13f, 1.0f, 100.0f})
    {
        const auto check = [&](const SharedPtr<Actions::FiniteTimeAction>& action, unsigned cycles, float distance)
        {
            callback->calls_ = 0;
            events = 0;
            node->SetPosition(Vector3::ZERO);
            actionManager->AddAction(action, node);
            actionManager->Update(timeStep);
            for (float time = 0.0f; time < action->GetDuration() + 0.1f; time += timeStep)
                actionManager->Update(timeStep);
            CHECK(actionManager->GetNumActions(node) == 0);
            CHECK(callback->calls_ == cycles);
            CHECK(events == cycles);
            CHECK(node->GetPosition().Equals(Vector3(distance, 0, 0), 0.001f));
        };

        for (const auto& [action, distance] : actions)
        {
            check(action, 1, distance);
            check(builder().Then(action).Repeat(3).Build(), 3, distance * 3);
            check(builder().Then(action).SineIn().Build(), 1, distance);
            check(builder().Then(action).BackIn().Build(), 1, distance);
            check(builder().Then(action).BackOut().Build(), 1, distance);
            check(builder().Then(action).ElasticOut().Build(), 1, distance);
            check(builder().Then(action).BounceInOut().Build(), 1, distance);
            check(builder().Then(action).Repeat(3).ElasticInOut().Build(), 3, distance * 3);
            check(builder().DelayTime(0.5f).Then(action).DelayTime(0.5f).Build(), 1, distance);
        }
    }
}

TEST_CASE("RepeatForever keeps the time between cycles")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto actionManager = MakeShared<ActionManager>(context, false);
    const auto callback = MakeShared<ActionCallback>(context);

    for (const float timeStep : {0.3f, 0.7f, 1.0f, 5.25f})
    {
        const auto node = MakeShared<Node>(context);
        callback->calls_ = 0;
        const auto move = ActionBuilder(context).MoveBy(1.0f, Vector3(1, 0, 0)).Build();
        ActionBuilder(context).Then(callback->MakeAction()).Then(move).RepeatForever().Run(actionManager, node);
        actionManager->Update(timeStep);
        for (int i = 0; i < 10; ++i)
            actionManager->Update(timeStep);
        CHECK(node->GetPosition().Equals(Vector3(timeStep * 10, 0, 0), 0.001f));
        CHECK(Abs(static_cast<int>(callback->calls_) - (FloorToInt(timeStep * 10) + 1)) <= 1);
        actionManager->CancelAllActions();
    }

    // An instant action does not repeat in the same frame.
    const auto node = MakeShared<Node>(context);
    callback->calls_ = 0;
    ActionBuilder(context).Then(callback->MakeAction()).RepeatForever().Run(actionManager, node);
    for (int i = 0; i < 10; ++i)
        actionManager->Update(1.0f);
    CHECK(callback->calls_ == 10);
}

TEST_CASE("Reversed Sequence goes back on the same path")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto actionManager = MakeShared<ActionManager>(context, false);
    const auto node = MakeShared<Node>(context);

    const auto sequence =
        ActionBuilder(context).MoveBy(1.0f, Vector3(10, 0, 0)).DelayTime(2.0f).MoveBy(3.0f, Vector3(0, 30, 0)).Build();
    ActionBuilder(context).Then(sequence).Then(sequence->Reverse()).Run(actionManager, node);
    CHECK(Equals(sequence->Reverse()->GetDuration(), 6.0f));

    ea::vector<Vector3> positions;
    for (int i = 0; i <= 24; ++i)
    {
        actionManager->Update(0.5f);
        positions.push_back(node->GetPosition());
    }
    CHECK(positions[12].Equals(Vector3(10, 30, 0), 0.001f));
    for (int i = 0; i <= 12; ++i)
        CHECK(positions[i].Equals(positions[24 - i], 0.001f));
}

TEST_CASE("Reversed Sequence runs CallFunc and SendEvent")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto actionManager = MakeShared<ActionManager>(context, false);
    const auto node = MakeShared<Node>(context);
    const auto receiver = MakeShared<CallReceiver>(context);
    ea::string arg;
    receiver->SubscribeToEvent(node, "Event", [&](VariantMap& args) { arg = args["A"].GetString(); });

    StringVariantMap data;
    data["A"] = "B";
    const auto sequence = ActionBuilder(context)
                              .MoveBy(1.0f, Vector3(10, 0, 0))
                              .CallFunc<CallReceiver>(receiver, &CallReceiver::Handle)
                              .SendEvent("Event", data)
                              .Build();
    actionManager->AddAction(sequence->Reverse(), node);
    actionManager->Update(0.0f);
    actionManager->Update(2.0f);

    CHECK(receiver->target_ == node);
    CHECK(arg == "B");
    CHECK(node->GetPosition().Equals(Vector3(-10, 0, 0)));
}

TEST_CASE("Reversed MoveByQuadratic goes back on the same path")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto actionManager = MakeShared<ActionManager>(context, false);
    const auto node = MakeShared<Node>(context);

    const auto action = ActionBuilder(context).MoveByQuadratic(1.0f, Vector3(8, 0, 0), Vector3(8, 16, 0)).Build();
    const auto run = [&](const SharedPtr<Actions::FiniteTimeAction>& action)
    {
        ea::vector<Vector3> positions;
        actionManager->AddAction(action, node);
        for (int i = 0; i <= 4; ++i)
        {
            actionManager->Update(0.25f);
            positions.push_back(node->GetPosition());
        }
        return positions;
    };

    const auto forward = run(action);
    const auto backward = run(action->Reverse());
    CHECK(forward[2].Equals(Vector3(6, 4, 0)));
    CHECK(forward[4].Equals(Vector3(8, 16, 0)));
    for (int i = 0; i <= 4; ++i)
        CHECK(forward[i].Equals(backward[4 - i], 0.0001f));
}

TEST_CASE("Reversed AttributeBlink blinks")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto action = MakeShared<Actions::AttributeBlink>(context);
    action->SetDuration(2.0f);
    action->SetAttributeName("Name");
    action->SetFrom("A");
    action->SetTo("B");
    action->SetNumOfBlinks(5);

    const auto reversed = action->Reverse();
    const auto blink = dynamic_cast<Actions::AttributeBlink*>(reversed.Get());
    REQUIRE(blink);
    CHECK(blink->GetNumOfBlinks() == 5);
    CHECK(blink->GetDuration() == 2.0f);
    CHECK(blink->GetAttributeName() == "Name");
    CHECK(blink->GetFrom() == Variant("B"));
    CHECK(blink->GetTo() == Variant("A"));
}

TEST_CASE("AttributeBlink count is serialized")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto action = MakeShared<Actions::AttributeBlink>(context);
    action->SetNumOfBlinks(5);
    CHECK(SaveAndLoadAction(action.Get())->GetNumOfBlinks() == 5);

    // Old files do not have the count.
    const ea::string oldFile = R"(<actions><default type="AttributeBlink"><args attribute="Name"/></default></actions>)";
    MemoryBuffer buffer(oldFile);
    const auto actionSet = MakeShared<ActionSet>(context);
    REQUIRE(actionSet->Load(buffer));
    const auto oldAction = dynamic_cast<Actions::AttributeBlink*>(actionSet->GetDefaultAction());
    REQUIRE(oldAction);
    CHECK(oldAction->GetNumOfBlinks() == 1);
}

TEST_CASE("Callbacks can change the actions during the update")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto actionManager = MakeShared<ActionManager>(context, false);
    const auto callback = MakeShared<ActionCallback>(context);
    ea::vector<SharedPtr<Node>> nodes;
    for (int i = 0; i < 10; ++i)
        nodes.push_back(MakeShared<Node>(context));

    SECTION("Cancel the target and add many targets")
    {
        callback->function_ = [&](Object* target)
        {
            actionManager->CancelAllActionsFromTarget(target);
            for (int i = 0; i < 1000; ++i)
            {
                nodes.push_back(MakeShared<Node>(context));
                actionManager->AddAction(ActionBuilder(context).DelayTime(1.0f).Build(), nodes.back());
            }
        };
        for (int i = 0; i < 10; ++i)
            actionManager->AddAction(callback->MakeAction(), nodes[i]);
        actionManager->Update(0.1f);
        CHECK(callback->calls_ == 10);
        for (int i = 0; i < 10; ++i)
            CHECK(actionManager->GetNumActions(nodes[i]) == 0);
        CHECK(actionManager->GetNumActions(nodes.back()) == 1);
    }

    SECTION("Cancel all actions")
    {
        callback->function_ = [&](Object* target) { actionManager->CancelAllActions(); };
        for (const auto& node : nodes)
            actionManager->AddAction(callback->MakeAction(), node);
        actionManager->Update(0.1f);
        CHECK(callback->calls_ == 1);
        for (const auto& node : nodes)
            CHECK(actionManager->GetNumActions(node) == 0);
    }

    SECTION("Release all targets")
    {
        callback->function_ = [&](Object* target) { nodes.clear(); };
        for (const auto& node : nodes)
            actionManager->AddAction(callback->MakeAction(), node);
        actionManager->Update(0.1f);
        CHECK(callback->calls_ == 1);
        actionManager->Update(0.1f);
    }
}

TEST_CASE("A finished action does not delay the next action")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto actionManager = MakeShared<ActionManager>(context, false);
    const auto node = MakeShared<Node>(context);

    ActionBuilder(context).DelayTime(1.0f).Run(actionManager, node);
    ActionBuilder(context).DelayTime(1.0f).Run(actionManager, node);
    ActionBuilder(context).MoveBy(10.0f, Vector3(10, 0, 0)).Run(actionManager, node);
    actionManager->Update(0.0f);
    actionManager->Update(5.0f);
    CHECK(actionManager->GetNumActions(node) == 1);
    CHECK(node->GetPosition().Equals(Vector3(5, 0, 0)));

    // A callback cancels an action that is before the current one, and one that is after it.
    const auto callback = MakeShared<ActionCallback>(context);
    actionManager->CancelAllActions();
    node->SetPosition(Vector3::ZERO);
    auto* before = ActionBuilder(context).DelayTime(10.0f).Run(actionManager, node);
    ActionBuilder(context).DelayTime(1.0f).Then(callback->MakeAction()).Run(actionManager, node);
    auto* after = ActionBuilder(context).DelayTime(10.0f).Run(actionManager, node);
    ActionBuilder(context).MoveBy(10.0f, Vector3(10, 0, 0)).Run(actionManager, node);
    callback->function_ = [&](Object*)
    {
        actionManager->CancelAction(before);
        actionManager->CancelAction(after);
    };
    actionManager->Update(0.0f);
    actionManager->Update(5.0f);
    CHECK(callback->calls_ == 1);
    CHECK(actionManager->GetNumActions(node) == 1);
    CHECK(node->GetPosition().Equals(Vector3(5, 0, 0)));
}

TEST_CASE("An interrupted blink restores the value")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto actionManager = MakeShared<ActionManager>(context, false);
    const auto callback = MakeShared<ActionCallback>(context);
    const auto blink = [&] { return ActionBuilder(context).Blink(1.0f, 1).Build(); };

    const SharedPtr<Actions::FiniteTimeAction> actions[] = {
        blink(),
        ActionBuilder(context).Then(blink()).SineInOut().Build(),
        ActionBuilder(context).Then(blink()).RepeatForever().Build(),
        ActionBuilder(context).Then(blink()).Repeat(5).Build(),
        ActionBuilder(context).Then(blink()).Also(ActionBuilder(context).DelayTime(5.0f).Build()).Build(),
        ActionBuilder(context).Then(blink()).DelayTime(1.0f).Build(),
    };

    for (const bool enabled : {true, false})
    {
        for (const auto& action : actions)
        {
            const auto node = MakeShared<Node>(context);
            node->SetEnabled(enabled);
            const auto start = [&]
            {
                auto* state = actionManager->AddAction(action, node);
                actionManager->Update(0.0f);
                CHECK(node->IsEnabled());
                actionManager->Update(0.75f);
                CHECK_FALSE(node->IsEnabled());
                return state;
            };

            start();
            actionManager->CancelAllActions();
            CHECK(node->IsEnabled() == enabled);
            CHECK(actionManager->GetNumActions(node) == 0);

            actionManager->CancelAction(start());
            CHECK(node->IsEnabled() == enabled);
            CHECK(actionManager->GetNumActions(node) == 0);

            start();
            actionManager->CompleteAllActionsOnTarget(node);
            CHECK(node->IsEnabled() == enabled);

            // A callback on the same target cancels the blink.
            start();
            callback->function_ = [&](Object* target) { actionManager->CancelAllActionsFromTarget(target); };
            actionManager->AddAction(callback->MakeAction(), node);
            actionManager->Update(0.0f);
            CHECK(node->IsEnabled() == enabled);
            CHECK(actionManager->GetNumActions(node) == 0);
        }
    }

    // The action cancels itself, and the rest of its step still has a target.
    Actions::ActionState* state{};
    const auto node = MakeShared<Node>(context);
    callback->function_ = [&](Object*) { actionManager->CancelAction(state); };
    state = ActionBuilder(context)
                .Then(callback->MakeAction())
                .MoveBy(1.0f, Vector3::ONE)
                .Then(blink())
                .Repeat(2)
                .Run(actionManager, node);
    actionManager->Update(0.0f);
    actionManager->Update(1.75f);
    CHECK(node->IsEnabled());
    CHECK(actionManager->GetNumActions(node) == 0);

    // The target dies before the action.
    auto deadNode = MakeShared<Node>(context);
    actionManager->AddAction(blink(), deadNode);
    deadNode = nullptr;
    actionManager->CancelAllActions();
}

TEST_CASE("CallFunc skips a dead receiver")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto actionManager = MakeShared<ActionManager>(context, false);
    const auto node = MakeShared<Node>(context);

    unsigned calls = 0;
    auto callback = MakeShared<ActionCallback>(context);
    callback->function_ = [&calls](Object*) { ++calls; };
    const auto action = ActionBuilder(context).DelayTime(1.0f).Then(callback->MakeAction()).Build();
    actionManager->AddAction(action, node);
    actionManager->Update(0.0f);
    actionManager->Update(2.0f);
    CHECK(calls == 1);

    actionManager->AddAction(action, node);
    actionManager->Update(0.0f);
    callback = nullptr;
    actionManager->Update(2.0f);
    CHECK(calls == 1);
    CHECK(actionManager->GetNumActions(node) == 0);

    // A custom handler can have no receiver.
    struct CustomHandler : public Actions::ActionCallHandler
    {
        explicit CustomHandler(unsigned& calls)
            : ActionCallHandler(nullptr)
            , calls_(calls)
        {
        }
        void Invoke(Object* target) override { ++calls_; }
        unsigned& calls_;
    };
    const auto handler = MakeShared<CustomHandler>(calls);
    CHECK(handler->GetReceiver() == nullptr);
    ActionBuilder(context).CallFunc(handler).Run(actionManager, node);
    actionManager->Update(0.0f);
    CHECK(calls == 2);
}

TEST_CASE("Empty action ends and does not leak")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto actionManager = MakeShared<ActionManager>(context, false);
    const WeakPtr<Actions::FiniteTimeAction> emptyAction{actionManager->GetEmptyAction()};
    const auto node = MakeShared<Node>(context);
    const auto otherNode = MakeShared<Node>(context);

    auto* state = actionManager->AddAction(emptyAction, node);
    CHECK(state->GetOriginalTarget() == node);
    actionManager->AddAction(emptyAction, otherNode);
    actionManager->Update(0.1f);
    CHECK(actionManager->GetNumActions(node) == 0);
    CHECK(actionManager->GetNumActions(otherNode) == 0);

    actionManager->CancelAction(actionManager->AddAction(emptyAction, node));
    CHECK(actionManager->GetNumActions(node) == 0);

    actionManager = nullptr;
    CHECK(emptyAction.Expired());
}

TEST_CASE("ScaleBy accepts a zero scale")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    if (!context->IsReflected<CustomAttributeTestObject>())
        CustomAttributeTestObject::RegisterObject(context);
    const auto actionManager = MakeShared<ActionManager>(context, false);

    const auto object = MakeShared<CustomAttributeTestObject>(context);
    object->scaleVec3_ = {0, 2, 3};
    object->scaleVec2_ = {0, 2};
    ActionBuilder(context).ScaleBy(1.0f, Vector3(4, 0, 2), "ScaleVec3").Run(actionManager, object);
    ActionBuilder(context).ScaleBy(1.0f, Vector2(4, 0), "ScaleVec2").Run(actionManager, object);
    actionManager->Update(0.0f);
    actionManager->Update(0.5f);
    CHECK(object->scaleVec3_.Equals(Vector3(0, 1, 4.5f)));
    CHECK(object->scaleVec2_.Equals(Vector2(0, 1)));
    // An external change still has an effect.
    object->scaleVec3_ *= 2.0f;
    actionManager->Update(1.0f);
    CHECK(object->scaleVec3_.Equals(Vector3(0, 0, 12)));
    CHECK(object->scaleVec2_.Equals(Vector2(0, 0)));

    // BounceOut reaches the zero scale and leaves it again.
    const auto node = MakeShared<Node>(context);
    ActionBuilder(context).ScaleBy(1.0f, Vector3::ZERO).BounceOut().Run(actionManager, node);
    actionManager->Update(0.0f);
    actionManager->Update(1.0f / 2.75f);
    CHECK(node->GetScale().Equals(Vector3::ZERO));
    actionManager->Update(0.5f / 2.75f);
    CHECK(node->GetScale().Equals(Vector3::ONE * 0.25f, 0.0001f));

    // The reverse of a zero scale changes nothing.
    const auto other = MakeShared<Node>(context);
    actionManager->AddAction(ActionBuilder(context).ScaleBy(1.0f, Vector3(0, 2, 1)).Build()->Reverse(), other);
    actionManager->Update(0.0f);
    CHECK(other->GetScale().Equals(Vector3::ONE));
    actionManager->Update(1.0f);
    CHECK(other->GetScale().Equals(Vector3(1.0f, 0.5f, 1.0f)));
}

TEST_CASE("Each ease can be reversed without an inner action")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto* actionManager = context->GetSubsystem<ActionManager>();
    unsigned numEases = 0;
    for (const auto& [type, reflection] : actionManager->GetObjectReflections())
    {
        const auto ease = DynamicCast<Actions::ActionEase>(reflection->CreateObject());
        if (!ease)
            continue;
        ++numEases;
        CHECK(ease->GetInnerAction() == actionManager->GetEmptyAction());
        CHECK(ease->Reverse());
    }
    CHECK(numEases == 15);
}

TEST_CASE("Paused actions can be resumed")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto actionManager = MakeShared<ActionManager>(context, false);
    const auto node = MakeShared<Node>(context);
    const auto moveX = ActionBuilder(context).MoveBy(10.0f, Vector3(10, 0, 0)).Build();
    const auto moveY = ActionBuilder(context).MoveBy(10.0f, Vector3(0, 10, 0)).Build();

    // The first action creates the target, and the second one finds it.
    auto* stateX = actionManager->AddAction(moveX, node, true);
    auto* stateY = actionManager->AddAction(moveY, node, true);
    actionManager->Update(0.0f);
    actionManager->Update(1.0f);
    CHECK(node->GetPosition().Equals(Vector3::ZERO));

    actionManager->SetActionPaused(stateY, false);
    actionManager->Update(0.0f);
    actionManager->Update(1.0f);
    CHECK(node->GetPosition().Equals(Vector3(0, 1, 0)));

    actionManager->SetActionPaused(stateX, false);
    actionManager->SetActionPaused(stateY, true);
    actionManager->Update(0.0f);
    actionManager->Update(2.0f);
    CHECK(node->GetPosition().Equals(Vector3(2, 1, 0)));

    actionManager->CompleteAllActions();
    CHECK(node->GetPosition().Equals(Vector3(10, 10, 0)));
}
