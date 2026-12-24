// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Resource/XMLFile.h>
#include <Urho3D/UI/MessageBox.h>
#include <Urho3D/UI/UIEvents.h>

namespace
{

SharedPtr<XMLFile> CreateLayout(Context* context, const ea::string& xml)
{
    auto file = MakeShared<XMLFile>(context);
    REQUIRE(file->FromString(xml));
    return file;
}

} // namespace

TEST_CASE("MessageBox destroys itself and its window on a button release")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto layout = CreateLayout(context,
        "<element type=\"Window\"><element type=\"Button\">"
        "<attribute name=\"Name\" value=\"OkButton\"/></element></element>");
    WeakPtr<MessageBox> box(new MessageBox(context, "Message", "Title", layout));
    REQUIRE(box->GetWindow());
    const WeakPtr<UIElement> window(box->GetWindow());
    const SharedPtr<UIElement> button(window->GetChild(ea::string("OkButton")));

    button->SendEvent(E_RELEASED, VariantMap{{Released::P_ELEMENT, button.Get()}});

    CHECK(box.Expired());
    CHECK(window.Expired());
}

TEST_CASE("MessageBox without a window does not leak")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto layout = CreateLayout(context, "<element type=\"NotAnElement\"/>");
    WeakPtr<MessageBox> box(new MessageBox(context, "Message", "Title", layout));
    REQUIRE(box);
    CHECK(box->GetWindow() == nullptr);

    Tests::RunFrame(context, 0.1f, 0.1f);

    CHECK(box.Expired());
}
