// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/UI/Menu.h>
#include <Urho3D/UI/Window.h>

namespace
{

SharedPtr<Menu> CreateMenu(UIElement* parent)
{
    auto menu = MakeShared<Menu>(parent->GetContext());
    parent->AddChild(menu);
    menu->SetPopup(MakeShared<Window>(parent->GetContext()));
    return menu;
}

} // namespace

TEST_CASE("Menu hover moves the open popup to the sibling menu")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto bar = MakeShared<UIElement>(context);
    auto first = CreateMenu(bar);
    auto second = CreateMenu(bar);
    first->ShowPopup(true);

    second->OnHover({}, {}, MOUSEB_NONE, QUAL_NONE, nullptr);

    CHECK_FALSE(first->GetShowPopup());
    CHECK(second->GetShowPopup());

    second->ShowPopup(false);
}

TEST_CASE("Menu accepts a null popup")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto bar = MakeShared<UIElement>(context);
    auto menu = CreateMenu(bar);
    menu->ShowPopup(true);
    const WeakPtr<UIElement> popup(menu->GetPopup());

    menu->SetPopup(nullptr);

    CHECK(menu->GetPopup() == nullptr);
    CHECK(popup.Expired());
}

TEST_CASE("Menu closes the replaced popup")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto bar = MakeShared<UIElement>(context);
    auto menu = CreateMenu(bar);
    menu->ShowPopup(true);
    const SharedPtr<UIElement> popup(menu->GetPopup());
    REQUIRE(popup->GetParent());

    menu->SetPopup(MakeShared<Window>(context));

    CHECK(popup->GetParent() == nullptr);
    CHECK_FALSE(menu->GetShowPopup());
}
