// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.

#include "../CommonUtils.h"

#include <Editor/Core/CommonEditorActionBuilders.h>
#include <Editor/Core/CommonEditorActions.h>
#include <Editor/Core/UndoManager.h>

#include <Urho3D/Graphics/AnimatedModel.h>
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

TEST_CASE("Undo of Is Enabled restores a selected parent and child")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* parent = scene->CreateChild("Parent");
    Node* child = parent->CreateChild("Child");
    parent->CreateComponent<AnimatedModel>(); // The attribute change affects whole nodes
    child->CreateComponent<AnimatedModel>();
    const unsigned parentId = parent->GetID();
    const unsigned childId = child->GetID();

    // The child is first, so the snapshot of the wrong node restores only the child
    const ea::vector<Node*> nodes{child, parent};
    const ObjectReflection* reflection = parent->GetReflection();
    const AttributeInfo& attribute = *reflection->GetAttribute("Is Enabled");

    ChangeAttributeBuffer buffer;
    const ChangeNodeAttributesActionBuilder builder(buffer, scene, nodes, attribute);
    for (Node* node : nodes)
        node->SetEnabled(false);
    const auto action = builder.Build();

    action->Undo();
    REQUIRE(scene->GetNode(parentId));
    REQUIRE(scene->GetNode(childId));
    CHECK(scene->GetNode(parentId)->IsEnabled());
    CHECK(scene->GetNode(childId)->IsEnabled());
}

namespace
{

/// Action that stays incomplete until the completion is forced.
class PendingTestAction : public EditorAction
{
public:
    explicit PendingTestAction(bool fail = false)
        : fail_(fail)
    {
    }

    bool IsTransparent() const override { return transparent_; }
    bool IsComplete() const override { return complete_; }
    void Complete(bool force) override
    {
        if (force && fail_)
            throw UndoException("Test");
        complete_ = complete_ || force;
    }
    void Redo() const override {}
    void Undo() const override { ++numUndo_; }

    const bool fail_{};
    bool transparent_{};
    bool complete_{};
    mutable unsigned numUndo_{};
};

} // namespace

TEST_CASE("Undo history drops an action that fails to complete")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto undoManager = MakeShared<UndoManager>(context);
    const auto first = MakeShared<PendingTestAction>();
    const auto second = MakeShared<PendingTestAction>();

    undoManager->PushAction(first);
    undoManager->NewFrame();
    undoManager->PushAction(MakeShared<PendingTestAction>(true));
    undoManager->NewFrame();
    CHECK_NOTHROW(undoManager->PushAction(second));

    CHECK(undoManager->Undo());
    CHECK(second->numUndo_ == 1);
    CHECK(undoManager->Undo());
    CHECK(first->numUndo_ == 1);
    CHECK_FALSE(undoManager->Undo());
}

TEST_CASE("Transparent action does not complete the incomplete action")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto undoManager = MakeShared<UndoManager>(context);
    const auto pending = MakeShared<PendingTestAction>();
    const auto selection = MakeShared<PendingTestAction>();
    selection->transparent_ = true;
    selection->complete_ = true;

    undoManager->PushAction(pending);
    undoManager->NewFrame();
    undoManager->PushAction(selection);
    CHECK_FALSE(pending->complete_);

    // The incomplete action stays on the top, so the owner can revert it
    CHECK(undoManager->Undo());
    CHECK(pending->numUndo_ == 1);
    CHECK(selection->numUndo_ == 0);

    // Selection is recorded again when nothing waits
    undoManager->PushAction(selection);
    CHECK(undoManager->Undo());
    CHECK(selection->numUndo_ == 1);
}

TEST_CASE("Undo history continues after the removal of blocked actions")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto undoManager = MakeShared<UndoManager>(context);
    const auto material = MakeShared<PendingTestAction>();
    const auto scene = MakeShared<PendingTestAction>();

    undoManager->PushAction(material);
    undoManager->NewFrame();
    undoManager->PushAction(scene);
    undoManager->RemoveActions([&](const EditorAction& action) { return &action == scene; });

    CHECK(undoManager->CanUndo());
    CHECK(undoManager->Undo());
    CHECK(material->numUndo_ == 1);
    CHECK(scene->numUndo_ == 0);
}

TEST_CASE("Undo restores the scene root")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    const unsigned childId = scene->CreateChild("Child")->GetID();

    const CreateComponentActionBuilder createBuilder(scene, AnimatedModel::GetTypeStatic());
    const auto createAction = createBuilder.Build(scene->CreateComponent<AnimatedModel>());
    createAction->Undo();
    CHECK_FALSE(scene->HasComponent<AnimatedModel>());
    createAction->Redo();
    REQUIRE(scene->HasComponent<AnimatedModel>());

    ChangeAttributeBuffer buffer;
    const ea::vector<Node*> nodes{scene, scene->GetNode(childId)};
    const ChangeNodeAttributesActionBuilder attributeBuilder(
        buffer, scene, nodes, *nodes[1]->GetReflection()->GetAttribute("Is Enabled"));
    nodes[1]->SetEnabled(false);
    const auto attributeAction = attributeBuilder.Build();
    attributeAction->Undo();
    REQUIRE(scene->GetNode(childId));
    CHECK(scene->GetNode(childId)->IsEnabled());

    const RemoveComponentActionBuilder removeBuilder(scene->GetComponent<AnimatedModel>());
    scene->RemoveComponent<AnimatedModel>();
    const auto removeAction = removeBuilder.Build();
    removeAction->Undo();
    CHECK(scene->HasComponent<AnimatedModel>());
    CHECK(scene->GetNode(childId));
}

TEST_CASE("Undo reports a node that cannot be restored")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* parent = scene->CreateChild("Parent");
    Node* node = parent->CreateChild("Node");
    const ChangeNodeSubtreeAction action(scene, PackedNodeData{node}, node);

    parent->Remove();
    CHECK_THROWS_AS(action.Undo(), UndoException);
}

TEST_CASE("Undo history drops the oldest actions")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto undoManager = MakeShared<UndoManager>(context);
    const WeakPtr<PendingTestAction> oldest{new PendingTestAction()};
    undoManager->PushAction(SharedPtr<EditorAction>(oldest.Get()));

    SharedPtr<PendingTestAction> action;
    for (unsigned i = 0; i < 500; ++i)
    {
        undoManager->NewFrame();
        action = MakeShared<PendingTestAction>();
        undoManager->PushAction(action);
    }

    CHECK(oldest.Expired());
    unsigned numSteps = 0;
    while (undoManager->Undo())
        ++numSteps;
    CHECK(numSteps == 500);
    CHECK(action->numUndo_ == 1);
}
