// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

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
