// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "RmlUtils.h"

#include <Urho3D/Resource/XMLFile.h>
#include <Urho3D/RmlUI/RmlCanvasComponent.h>
#include <Urho3D/RmlUI/RmlUI.h>
#include <Urho3D/RmlUI/RmlUIComponent.h>
#include <Urho3D/Scene/Scene.h>

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/ElementDocument.h>

namespace
{

class ModelComponent : public RmlUIComponent
{
    URHO3D_OBJECT(ModelComponent, RmlUIComponent);

public:
    using RmlUIComponent::RmlUIComponent;
    using RmlUIComponent::DirtyVariable;
    using RmlUIComponent::IsVariableDirty;

private:
    ea::string GetDataModelName() override { return "test_model"; }
    void OnDataModelInitialized() override { BindDataModelVariant("value", &value_); }

    Variant value_{1};
};

bool HasDataModel(Rml::Context* context)
{
    Rml::DataModelConstructor constructor = context->GetDataModel("test_model");
    return static_cast<bool>(constructor);
}

float GetDocumentWidth(RmlUIComponent* component)
{
    return component->GetDocument()->GetBox().GetSize(Rml::BoxArea::Content).x;
}

} // namespace

TEST_CASE("RmlUIComponent keeps the size on scene load")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    Tests::ScopedRmlFiles files(context);

    auto scene = MakeShared<Scene>(context);
    auto source = scene->CreateChild("UI")->CreateComponent<RmlUIComponent>();
    source->SetAutoSize(false);
    source->SetSize({200.0f, 100.0f});
    source->SetResource("rmltest://test.rml");
    REQUIRE(source->GetDocument());
    REQUIRE(GetDocumentWidth(source) == 200.0f);

    auto xml = MakeShared<XMLFile>(context);
    XMLElement root = xml->CreateRoot("scene");
    REQUIRE(scene->SaveXML(root));

    auto loadedScene = MakeShared<Scene>(context);
    REQUIRE(loadedScene->LoadXML(root));
    auto loaded = loadedScene->GetChild("UI")->GetComponent<RmlUIComponent>();

    CHECK_FALSE(loaded->GetAutoSize());
    REQUIRE(loaded->GetDocument());
    CHECK(GetDocumentWidth(loaded) == 200.0f);
}

TEST_CASE("RmlUIComponent drops the data model when the canvas is removed")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    Tests::ScopedRmlFiles files(context);
    if (!context->IsReflected<ModelComponent>())
        context->AddFactoryReflection<ModelComponent>();

    auto scene = MakeShared<Scene>(context);
    Node* node = scene->CreateChild("UI");
    node->CreateComponent<RmlCanvasComponent>();
    auto component = node->CreateComponent<ModelComponent>();
    component->SetResource("rmltest://test.rml");
    REQUIRE(component->GetDocument());
    component->DirtyVariable("value");
    REQUIRE(component->IsVariableDirty("value"));

    node->RemoveComponent<RmlCanvasComponent>();

    CHECK_FALSE(component->GetDocument());
    CHECK_FALSE(component->IsVariableDirty("value"));
}

TEST_CASE("RmlUIComponent ignores a canvas resize after the document closes")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    Tests::ScopedRmlFiles files(context);

    auto scene = MakeShared<Scene>(context);
    auto component = scene->CreateChild()->CreateComponent<RmlUIComponent>();
    component->SetUseNormalizedCoordinates(true);
    component->SetResource("rmltest://test.rml");
    REQUIRE(component->GetDocument());
    component->GetDocument()->Close();
    REQUIRE_FALSE(component->GetDocument());

    component->GetUI()->SetRenderTarget(nullptr);
}

TEST_CASE("RmlUIComponent removes the data model of a document that closed itself")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    Tests::ScopedRmlFiles files(context);
    if (!context->IsReflected<ModelComponent>())
        context->AddFactoryReflection<ModelComponent>();

    auto scene = MakeShared<Scene>(context);
    Node* node = scene->CreateChild();
    auto component = node->CreateComponent<ModelComponent>();
    component->SetResource("rmltest://test.rml");
    REQUIRE(component->GetDocument());
    Rml::Context* rmlContext = component->GetUI()->GetRmlContext();
    component->GetDocument()->Close();
    REQUIRE(HasDataModel(rmlContext));

    node->RemoveComponent(component);

    CHECK_FALSE(HasDataModel(rmlContext));
}

TEST_CASE("RmlUIComponent moves the document to the zero position")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    Tests::ScopedRmlFiles files(context);

    auto scene = MakeShared<Scene>(context);
    auto component = scene->CreateChild()->CreateComponent<RmlUIComponent>();
    component->SetResource("rmltest://moved.rml");
    REQUIRE(component->GetDocument());
    component->GetUI()->GetRmlContext()->Update();
    REQUIRE(component->GetPosition() == Vector2(100.0f, 100.0f));

    component->SetPosition(Vector2::ZERO);

    CHECK(component->GetPosition() == Vector2::ZERO);
}
