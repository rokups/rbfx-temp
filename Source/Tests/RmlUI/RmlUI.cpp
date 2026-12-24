// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "RmlUtils.h"

#include <Urho3D/Input/Input.h>
#include <Urho3D/Input/InputEvents.h>
#include <Urho3D/RmlUI/RmlUI.h>

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/ElementDocument.h>

namespace
{

void SendMouseMove(Context* context, const IntVector2& position)
{
    using namespace MouseMove;
    auto input = context->GetSubsystem<Input>();
    VariantMap& eventData = input->GetEventDataMap();
    eventData[P_X] = position.x_;
    eventData[P_Y] = position.y_;
    input->SendEvent(E_MOUSEMOVE, eventData);
}

} // namespace

TEST_CASE("RmlUI removes the hover when the mouse position is negative")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    Tests::ScopedRmlFiles files(context);

    auto ui = MakeShared<RmlUI>(context, "HoverTest");
    Rml::ElementDocument* document = ui->LoadDocument("rmltest://test.rml");
    REQUIRE(document);
    document->Show();
    ui->GetRmlContext()->Update();

    SendMouseMove(context, {10, 10});
    REQUIRE(ui->IsHovered());

    SendMouseMove(context, {-1, -1});
    CHECK_FALSE(ui->IsHovered());
}
