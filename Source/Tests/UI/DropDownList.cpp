// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Resource/XMLFile.h>
#include <Urho3D/UI/DropDownList.h>
#include <Urho3D/UI/Text.h>

TEST_CASE("DropDownList keeps the selection when a style is applied")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto style = MakeShared<XMLFile>(context);
    REQUIRE(style->FromString("<elements><element type=\"DropDownList\"/></elements>"));
    auto list = MakeShared<DropDownList>(context);
    for (unsigned i = 0; i < 3; ++i)
        list->AddItem(new Text(context));
    list->SetSelection(2);

    list->SetStyle("DropDownList", style);

    CHECK(list->GetSelection() == 2);
}

TEST_CASE("DropDownList applies the selection attribute after the items are loaded")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto list = MakeShared<DropDownList>(context);
    list->SetAttribute("Selection", 1u);
    for (unsigned i = 0; i < 3; ++i)
        list->AddItem(new Text(context));

    list->ApplyAttributes();

    CHECK(list->GetSelection() == 1);
}
