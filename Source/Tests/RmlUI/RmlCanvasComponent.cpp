// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Texture2D.h>
#include <Urho3D/IO/VectorBuffer.h>
#include <Urho3D/Resource/XMLFile.h>
#include <Urho3D/RmlUI/RmlCanvasComponent.h>
#include <Urho3D/RmlUI/RmlUI.h>
#include <Urho3D/Scene/Scene.h>

TEST_CASE("RmlCanvasComponent takes a texture without graphics")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto scene = MakeShared<Scene>(context);
    auto canvas = scene->CreateChild()->CreateComponent<RmlCanvasComponent>();
    canvas->SetTexture(MakeShared<Texture2D>(context));
    canvas->SetUISize({256, 128});

    CHECK(canvas->GetTexture()->GetSize() == IntVector2(256, 128));
}

TEST_CASE("RmlCanvasComponent saves the disabled state")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto scene = MakeShared<Scene>(context);
    scene->CreateChild("UI")->CreateComponent<RmlCanvasComponent>()->SetEnabled(false);

    auto xml = MakeShared<XMLFile>(context);
    XMLElement root = xml->CreateRoot("scene");
    REQUIRE(scene->SaveXML(root));
    auto loadedScene = MakeShared<Scene>(context);
    REQUIRE(loadedScene->LoadXML(root));

    CHECK_FALSE(loadedScene->GetChild("UI")->GetComponent<RmlCanvasComponent>()->IsEnabled());
}

TEST_CASE("RmlCanvasComponent loads binary data without the enabled state")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto canvas = scene->CreateChild()->CreateComponent<RmlCanvasComponent>();

    VectorBuffer buffer;
    buffer.WriteResourceRef(ResourceRef(Texture2D::GetTypeStatic())); // Texture
    buffer.WriteBool(false); // Remap Mouse Position
    buffer.WriteColor(Color::RED); // Clear Color
    buffer.Seek(0);
    canvas->Load(buffer);

    CHECK(canvas->IsEnabled());
    CHECK_FALSE(canvas->GetRemapMousePos());
    CHECK(canvas->GetClearColor() == Color::RED);
}

TEST_CASE("RmlCanvasComponent stops when its node is disabled")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto scene = MakeShared<Scene>(context);
    Node* node = scene->CreateChild();
    auto canvas = node->CreateComponent<RmlCanvasComponent>();
    node->SetEnabled(false);

    CHECK(canvas->GetUI()->GetBlockEvents());
}

TEST_CASE("RmlCanvasComponent does not render without a render surface")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto scene = MakeShared<Scene>(context);
    auto canvas = scene->CreateChild()->CreateComponent<RmlCanvasComponent>();

    CHECK_FALSE(canvas->GetUI()->IsRendering());
}
