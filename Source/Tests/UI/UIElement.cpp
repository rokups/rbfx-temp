// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Scene/ObjectAnimation.h>
#include <Urho3D/Scene/ValueAnimation.h>
#include <Urho3D/UI/UI.h>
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

namespace
{

class FailingElement : public UIElement
{
    URHO3D_OBJECT(FailingElement, UIElement);

public:
    using UIElement::UIElement;
    bool LoadXML(const XMLElement& source, XMLFile* styleFile) override { return false; }
};

} // namespace

TEST_CASE("UIElement removes a child that fails to load")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    if (!context->IsReflected<FailingElement>())
        context->AddFactoryReflection<FailingElement>();
    auto xml = MakeShared<XMLFile>(context);
    XMLElement source = xml->CreateRoot("element");
    source.SetAttribute("type", "FailingElement");
    auto element = MakeShared<UIElement>(context);

    CHECK(element->LoadChildXML(source, nullptr) == nullptr);
    CHECK(element->GetNumChildren() == 0);
}

TEST_CASE("Failed UI layout load returns null and keeps layout updates on")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    if (!context->IsReflected<FailingElement>())
        context->AddFactoryReflection<FailingElement>();
    auto xml = MakeShared<XMLFile>(context);
    XMLElement source = xml->CreateRoot("element");
    source.CreateChild("element").SetAttribute("type", "FailingElement");

    CHECK(context->GetSubsystem<UI>()->LoadLayout(xml) == nullptr);

    auto element = MakeShared<UIElement>(context);
    CHECK_FALSE(element->LoadXML(source));
    element->RemoveAllChildren();
    element->SetLayoutMode(LM_VERTICAL);
    element->CreateChild<UIElement>()->SetFixedSize(10, 10);
    UIElement* second = element->CreateChild<UIElement>();
    second->SetFixedSize(10, 10);
    CHECK(second->GetPosition().y_ == 10);
}

TEST_CASE("Indented child keeps its size in a horizontal layout")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto element = MakeShared<UIElement>(context);
    element->SetFixedSize(200, 20);
    element->SetLayoutMode(LM_HORIZONTAL);
    UIElement* child = element->CreateChild<UIElement>();

    child->SetIndent(1);

    CHECK(child->GetWidth() > 100);
}

TEST_CASE("Anchor change moves a UI element without enabled anchors")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto element = MakeShared<UIElement>(context);
    element->SetSize(100, 100);
    UIElement* child = element->CreateChild<UIElement>();
    REQUIRE(child->GetScreenPosition() == IntVector2::ZERO);

    child->SetMinAnchor(0.5f, 0.5f);

    CHECK(child->GetScreenPosition() == IntVector2(50, 50));
}

TEST_CASE("UIElement updates the derived color with SetUseDerivedOpacity")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto element = MakeShared<UIElement>(context);
    element->SetOpacity(0.5f);
    UIElement* child = element->CreateChild<UIElement>();
    REQUIRE(child->GetDerivedColor().a_ == 0.5f);

    child->SetUseDerivedOpacity(false);

    CHECK(child->GetDerivedColor().a_ == 1.0f);
}

TEST_CASE("UIElement rejects a bad attribute animation path")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto element = MakeShared<UIElement>(context);
    auto animation = MakeShared<ValueAnimation>(context);
    animation->SetKeyFrame(0.0f, Color::WHITE);
    animation->SetKeyFrame(1.0f, Color::RED);
    // Object animations resolve their paths through the element hierarchy
    auto objectAnimation = MakeShared<ObjectAnimation>(context);
    for (const char* path : {"/", "#/Color", "a/Color"})
        objectAnimation->AddAttributeAnimation(path, animation);

    element->SetObjectAnimation(objectAnimation);

    CHECK(element->GetAttributeAnimation("Color") == nullptr);
}
