// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/UI/UIEvents.h>
#include <Urho3D/Input/Input.h>
#include <Urho3D/Input/InputEvents.h>
#include <Urho3D/UI/UI.h>
#include <Urho3D/UI/Window.h>

TEST_CASE("Disabling a popup modal keeps the variables of both elements")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto ui = MakeShared<UI>(context);
    UIElement* parent = ui->GetRoot()->CreateChild<UIElement>();
    UIElement* origin = parent->CreateChild<UIElement>();
    auto popup = MakeShared<Window>(context);
    popup->SetVar("Origin", origin);
    popup->SetVar("Marker", 1);

    ui->SetModalElement(popup, true);
    ui->SetModalElement(popup, false);

    CHECK(popup->GetVar("Marker") == Variant(1));
    CHECK_FALSE(parent->GetVars().contains("OriginalParent"));
    CHECK(parent->GetParent() == ui->GetRoot());
}

namespace
{

/// Stands for the root of a 3D UI: system positions and UI positions differ.
class ShiftedRoot : public UIElement
{
    URHO3D_OBJECT(ShiftedRoot, UIElement);

public:
    using UIElement::UIElement;
    IntVector2 ScreenToElement(const IntVector2& screenPos) override { return screenPos - IntVector2(500, 0); }
};

void SendTouch(Context* context, StringHash eventType, int id, const IntVector2& pos, const IntVector2& delta = {})
{
    using namespace TouchMove;
    VariantMap data;
    data[P_TOUCHID] = id;
    data[P_X] = pos.x_;
    data[P_Y] = pos.y_;
    data[P_DX] = delta.x_;
    data[P_DY] = delta.y_;
    context->GetSubsystem<Input>()->SendEvent(eventType, data);
}

} // namespace

TEST_CASE("UI converts touch positions with the root element")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto ui = MakeShared<UI>(context);
    auto root = MakeShared<ShiftedRoot>(context);
    root->SetSize(200, 200);
    ui->SetRoot(root);
    UIElement* element = root->CreateChild<UIElement>();
    element->SetSize(100, 100);
    element->SetEnabled(true);
    unsigned numClicks = 0;
    ui->SubscribeToEvent(element, E_CLICK, [&] { ++numClicks; });

    SendTouch(context, E_TOUCHBEGIN, 0, {510, 10});
    SendTouch(context, E_TOUCHEND, 0, {510, 10});

    CHECK(numClicks == 1);
}
