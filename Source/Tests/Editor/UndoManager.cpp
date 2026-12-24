// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.

#include "../CommonUtils.h"

#include <Editor/Core/CommonEditorActionBuilders.h>
#include <Editor/Core/CommonEditorActions.h>
#include <Editor/Core/UndoManager.h>

#include <Urho3D/Scene/Scene.h>

TEST_CASE("Undo does not merge edits of different attributes")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto undoManager = MakeShared<UndoManager>(context);
    auto scene = MakeShared<Scene>(context);
    const ea::vector<Node*> nodes{scene->CreateChild("Old")};

    nodes[0]->SetName("New");
    undoManager->PushAction(MakeShared<ChangeNodeAttributesAction>(
        scene, "Name", nodes, VariantVector{"Old"}, VariantVector{"New"}));
    nodes[0]->SetEnabled(false);
    undoManager->PushAction(MakeShared<ChangeNodeAttributesAction>(
        scene, "Is Enabled", nodes, VariantVector{true}, VariantVector{false}));

    REQUIRE(undoManager->Undo());
    CHECK(nodes[0]->GetName() == "Old");
    CHECK(nodes[0]->IsEnabled());

    REQUIRE(undoManager->Redo());
    CHECK(nodes[0]->GetName() == "New");
    CHECK_FALSE(nodes[0]->IsEnabled());
}
