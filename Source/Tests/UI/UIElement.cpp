// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Resource/XMLFile.h>
#include <Urho3D/UI/UIElement.h>

TEST_CASE("UIElement color gradient survives a style that sets Color")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto style = MakeShared<XMLFile>(context);
    XMLElement attribute = style->CreateRoot("elements").CreateChild("element");
    attribute.SetAttribute("type", "UIElement");
    attribute = attribute.CreateChild("attribute");
    attribute.SetAttribute("name", "Color");
    attribute.SetAttribute("value", "0.85 0.85 0.85 1");

    auto element = MakeShared<UIElement>(context);
    SECTION("White top left corner")
    {
        element->SetColor(C_TOPRIGHT, Color::RED);
        element->SetColor(C_BOTTOMRIGHT, Color::RED);
    }
    SECTION("White top right corner")
    {
        element->SetColor(C_TOPLEFT, Color::RED);
    }

    auto xml = MakeShared<XMLFile>(context);
    XMLElement root = xml->CreateRoot("element");
    REQUIRE(element->SaveXML(root));
    auto loaded = MakeShared<UIElement>(context);
    REQUIRE(loaded->LoadXML(root, style));

    for (Corner corner : {C_TOPLEFT, C_TOPRIGHT, C_BOTTOMLEFT, C_BOTTOMRIGHT})
        CHECK(loaded->GetColor(corner) == element->GetColor(corner));
}

TEST_CASE("UIElement color gradient survives save and load")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto element = MakeShared<UIElement>(context);
    element->SetColor(C_TOPLEFT, Color::RED);

    auto xml = MakeShared<XMLFile>(context);
    XMLElement root = xml->CreateRoot("element");
    REQUIRE(element->SaveXML(root));
    auto loaded = MakeShared<UIElement>(context);
    REQUIRE(loaded->LoadXML(root));

    CHECK(loaded->GetColor(C_TOPLEFT) == Color::RED);
    CHECK(loaded->GetColor(C_TOPRIGHT) == Color::WHITE);
}
