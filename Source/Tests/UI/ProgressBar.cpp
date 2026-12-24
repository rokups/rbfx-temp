// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Resource/XMLFile.h>
#include <Urho3D/UI/ProgressBar.h>
#include <Urho3D/UI/Text.h>

namespace
{

ea::string GetPercentText(ProgressBar* bar)
{
    return bar->GetChildStaticCast<Text>(ea::string("S_Text"))->GetText();
}

} // namespace

TEST_CASE("ProgressBar with range 0 shows 0 percent")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto bar = MakeShared<ProgressBar>(context);

    bar->SetRange(0.0f);

    CHECK(GetPercentText(bar) == "0 %");
}

TEST_CASE("ProgressBar applies the text style only when the style changes")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto style = MakeShared<XMLFile>(context);
    REQUIRE(style->FromString("<elements><element type=\"Text\">"
        "<attribute name=\"Color\" value=\"1 0 0 1\"/></element></elements>"));
    auto bar = MakeShared<ProgressBar>(context);
    bar->SetDefaultStyle(style);
    auto text = bar->GetChildStaticCast<Text>(ea::string("S_Text"));

    bar->SetValue(0.5f);
    CHECK(text->GetColor(C_TOPLEFT) == Color::RED);

    text->SetColor(Color::GREEN);
    bar->SetValue(0.7f);
    CHECK(text->GetColor(C_TOPLEFT) == Color::GREEN);
}

TEST_CASE("ProgressBar clamps the value to a smaller range")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto bar = MakeShared<ProgressBar>(context);
    bar->SetValue(1.0f);

    bar->SetRange(0.5f);

    CHECK(bar->GetValue() == 0.5f);
    CHECK(GetPercentText(bar) == "100 %");
}

TEST_CASE("ProgressBar saves the enabled state")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto bar = MakeShared<ProgressBar>(context);
    bar->SetEnabled(true);
    auto file = MakeShared<XMLFile>(context);
    XMLElement root = file->CreateRoot("element");
    REQUIRE(bar->SaveXML(root));

    auto loaded = MakeShared<ProgressBar>(context);
    REQUIRE(loaded->LoadXML(root));

    CHECK(loaded->IsEnabled());
}

TEST_CASE("ProgressBar does not save the implicit attributes of the text")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto bar = MakeShared<ProgressBar>(context);
    bar->SetSize(100, 20);
    bar->SetValue(0.5f);
    auto file = MakeShared<XMLFile>(context);
    XMLElement root = file->CreateRoot("element");
    REQUIRE(bar->SaveXML(root));

    const XMLElement text = root.GetChild("element").GetNext("element");
    REQUIRE(text);
    for (XMLElement attr = text.GetChild("attribute"); attr; attr = attr.GetNext("attribute"))
    {
        CHECK(attr.GetAttribute("name") != "Name");
        CHECK(attr.GetAttribute("name") != "Position");
        CHECK(attr.GetAttribute("name") != "Size");
    }
}
