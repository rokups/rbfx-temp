// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/UI/ListView.h>
#include <Urho3D/UI/Text.h>
#include <Urho3D/UI/UIEvents.h>

namespace
{

SharedPtr<ListView> CreateList(Context* context, unsigned numItems, bool hierarchy = false)
{
    auto list = MakeShared<ListView>(context);
    list->SetHighlightMode(HM_ALWAYS);
    list->SetMultiselect(true);
    list->SetHierarchyMode(hierarchy);
    for (unsigned i = 0; i < numItems; ++i)
        list->AddItem(new Text(context));
    return list;
}

UIElement* AddChildItem(ListView* list, UIElement* parent)
{
    auto item = MakeShared<Text>(list->GetContext());
    list->InsertItem(M_MAX_UNSIGNED, item, parent);
    return item;
}

} // namespace

TEST_CASE("ListView keeps the selection when a tree item with children is removed")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto list = CreateList(context, 1, true);
    UIElement* parent = list->GetItem(0);
    AddChildItem(list, parent);
    AddChildItem(list, parent);
    list->AddItem(new Text(context));
    list->SetSelections({1, 3});

    list->RemoveItem(parent);

    CHECK(list->GetNumItems() == 1);
    CHECK(list->GetSelections() == ea::vector<unsigned>{0});
}

TEST_CASE("ListView highlights the correct item after removal")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto list = CreateList(context, 3);
    list->SetSelection(2);

    list->RemoveItem(0u);

    CHECK_FALSE(list->GetItem(0)->IsSelected());
    CHECK(list->GetItem(1)->IsSelected());
}

TEST_CASE("ListView hides a new child below a collapsed ancestor")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto list = CreateList(context, 1, true);
    UIElement* parent = AddChildItem(list, list->GetItem(0));
    list->Expand(0, false);

    UIElement* child = AddChildItem(list, parent);
    CHECK_FALSE(child->IsVisible());

    list->Expand(0, true);
    CHECK(child->IsVisible());
}

TEST_CASE("Tree ListView accepts a child added to the container directly")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto list = CreateList(context, 0, true);

    list->GetContentElement()->CreateChild<Text>();
    list->GetContentElement()->UpdateLayout();

    CHECK(list->GetNumItems() == 1);
}

TEST_CASE("ListView changes the selection of an empty list")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto list = CreateList(context, 0);

    list->ChangeSelection(5);
    list->ChangeSelection(-5);

    CHECK(list->GetSelections().empty());
}

TEST_CASE("ListView deselect handler can clear the selection")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto list = CreateList(context, 3);
    list->SetSelections({0, 1, 2});

    bool cleared = false;
    list->SubscribeToEvent(list, E_ITEMDESELECTED, [&]
    {
        if (!cleared)
        {
            cleared = true;
            list->ClearSelection();
        }
    });
    list->SetSelections({0});

    CHECK(list->GetSelections() == ea::vector<unsigned>{0});
}

TEST_CASE("ListView highlight follows the selected item on insert")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto list = CreateList(context, 2);
    list->SetSelection(1);

    list->InsertItem(0, new Text(context));

    CHECK(list->GetSelection() == 2);
    CHECK_FALSE(list->GetItem(1)->IsSelected());
    CHECK(list->GetItem(2)->IsSelected());
}

TEST_CASE("ListView sends an event when a selected item is removed")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto list = CreateList(context, 3);
    list->SetSelection(1);
    unsigned numEvents = 0;
    list->SubscribeToEvent(list, E_SELECTIONCHANGED, [&] { ++numEvents; });

    list->RemoveItem(0u);
    CHECK(numEvents == 0);

    list->RemoveItem(0u);
    CHECK(numEvents == 1);
    CHECK(list->GetSelections().empty());
}

TEST_CASE("ListView clears the selection when the hierarchy mode changes")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto list = CreateList(context, 2);
    list->SetSelection(1);
    // A handler that always keeps one item selected
    unsigned numEvents = 0;
    list->SubscribeToEvent(list, E_SELECTIONCHANGED, [&]
    {
        ++numEvents;
        if (list->GetSelections().empty() && list->GetNumItems() > 0)
            list->SetSelection(0);
    });

    list->SetHierarchyMode(true);

    CHECK(numEvents == 1);

    CHECK(list->GetSelections().empty());
}
