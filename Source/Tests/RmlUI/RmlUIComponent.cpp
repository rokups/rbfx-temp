// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "RmlUtils.h"

#include <Urho3D/Resource/XMLFile.h>
#include <Urho3D/RmlUI/RmlUI.h>
#include <Urho3D/RmlUI/RmlUIComponent.h>
#include <Urho3D/Scene/Scene.h>

#include <RmlUi/Core/ElementDocument.h>

namespace
{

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
