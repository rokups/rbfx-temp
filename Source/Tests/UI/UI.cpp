// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/UI/Cursor.h>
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

namespace
{

/// UI with a software cursor, which gives the position of mouse events in headless mode.
SharedPtr<UI> CreateMouseUI(Context* context)
{
    auto ui = MakeShared<UI>(context);
    ui->GetRoot()->SetSize(1024, 768);
    ui->SetCursor(MakeShared<Cursor>(context));
    return ui;
}

void SendMouse(UI* ui, StringHash eventType, const IntVector2& pos, MouseButtonFlags buttons)
{
    // A locked mouse moves the cursor by the delta only, so place the cursor directly
    ui->GetCursor()->SetPosition(pos);

    using namespace MouseMove;
    VariantMap data;
    data[P_X] = pos.x_;
    data[P_Y] = pos.y_;
    data[P_BUTTONS] = static_cast<unsigned>(buttons);
    data[MouseButtonDown::P_BUTTON] = static_cast<unsigned>(MOUSEB_LEFT);
    ui->GetContext()->GetSubsystem<Input>()->SendEvent(eventType, data);
}

} // namespace

TEST_CASE("UI ends the drag of a hidden element once")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto ui = CreateMouseUI(context);
    UIElement* element = ui->GetRoot()->CreateChild<UIElement>();
    element->SetSize(100, 100);
    element->SetEnabled(true);
    unsigned numDragEnds = 0;
    ui->SubscribeToEvent(element, E_DRAGEND, [&] { ++numDragEnds; });

    SendMouse(ui, E_MOUSEMOVE, {10, 10}, MOUSEB_NONE);
    SendMouse(ui, E_MOUSEBUTTONDOWN, {10, 10}, MOUSEB_LEFT);
    SendMouse(ui, E_MOUSEMOVE, {60, 60}, MOUSEB_LEFT);
    element->SetVisible(false);
    SendMouse(ui, E_MOUSEMOVE, {70, 70}, MOUSEB_LEFT);
    SendMouse(ui, E_MOUSEMOVE, {80, 80}, MOUSEB_LEFT);

    CHECK(numDragEnds == 1);
}

TEST_CASE("UI reports all dragged elements")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto ui = MakeShared<UI>(context);
    ui->GetRoot()->SetSize(1024, 768);
    for (int x : {0, 200})
    {
        UIElement* element = ui->GetRoot()->CreateChild<UIElement>();
        element->SetPosition(x, 0);
        element->SetSize(100, 100);
        element->SetEnabled(true);
    }

    SendTouch(context, E_TOUCHBEGIN, 0, {10, 10});
    SendTouch(context, E_TOUCHBEGIN, 1, {210, 10});
    SendTouch(context, E_TOUCHMOVE, 0, {60, 60}, {50, 50});
    CHECK(ui->GetDragElements().size() == 1);
    SendTouch(context, E_TOUCHMOVE, 1, {260, 60}, {50, 50});
    CHECK(ui->GetDragElements().size() == 2);

    ui->GetRoot()->RemoveChildAtIndex(0);
    CHECK(ui->GetDragElements().size() == 1);
}

TEST_CASE("UI removes a closed modal window without a parent")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto ui = MakeShared<UI>(context);
    auto window = MakeShared<Window>(context);

    ui->SetModalElement(window, true);
    ui->SetModalElement(window, false);

    CHECK_FALSE(ui->HasModalElement());
    CHECK(window->GetParent() == nullptr);
}

TEST_CASE("UI detects a double click on empty space")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto ui = CreateMouseUI(context);
    ui->SetMaxDoubleClickDistance(10.0f);
    unsigned numDoubleClicks = 0;
    ui->SubscribeToEvent(ui, E_UIMOUSEDOUBLECLICK, [&] { ++numDoubleClicks; });

    SendMouse(ui, E_MOUSEMOVE, {500, 500}, MOUSEB_NONE);
    SendMouse(ui, E_MOUSEBUTTONDOWN, {500, 500}, MOUSEB_LEFT);
    SendMouse(ui, E_MOUSEBUTTONDOWN, {500, 500}, MOUSEB_LEFT);

    CHECK(numDoubleClicks == 1);
}
