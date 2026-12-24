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

TEST_CASE("RmlUI remaps the position of a touch release")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto ui = MakeShared<RmlUI>(context, "TouchTest");
    ea::vector<IntVector2> remapped;
    ui->OnMouseMoveEvent.Subscribe(ui.Get(), [&](IntVector2& position) { remapped.push_back(position); });

    using namespace TouchEnd;
    auto input = context->GetSubsystem<Input>();
    VariantMap& eventData = input->GetEventDataMap();
    eventData[P_TOUCHID] = 0;
    eventData[P_X] = 10;
    eventData[P_Y] = 20;
    input->SendEvent(E_TOUCHEND, eventData);

    CHECK(remapped == ea::vector<IntVector2>{{10, 20}});
}

TEST_CASE("RmlUI hot reload updates the documents of all contexts")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    Tests::ScopedRmlFiles files(context);

    auto first = MakeShared<RmlUI>(context, "ReloadTest1");
    auto second = MakeShared<RmlUI>(context, "ReloadTest2");
    int numReloaded = 0;
    for (RmlUI* ui : {first.Get(), second.Get()})
    {
        REQUIRE(ui->LoadDocument("rmltest://test.rml"));
        ui->OnDocumentReloaded.Subscribe(ui, [&](const RmlDocumentReloadedArgs&) { ++numReloaded; });
    }

    files.files_->SendFileChangedEvent("test.rml");

    CHECK(numReloaded == 2);
}

TEST_CASE("RmlUI ignores touches after the first")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto ui = MakeShared<RmlUI>(context, "SecondTouchTest");
    int numEvents = 0;
    ui->OnMouseMoveEvent.Subscribe(ui.Get(), [&](IntVector2&) { ++numEvents; });

    using namespace TouchBegin;
    auto input = context->GetSubsystem<Input>();
    VariantMap& eventData = input->GetEventDataMap();
    eventData[P_TOUCHID] = 1;
    eventData[P_X] = 10;
    eventData[P_Y] = 20;
    input->SendEvent(E_TOUCHBEGIN, eventData);

    CHECK(numEvents == 0);
}
