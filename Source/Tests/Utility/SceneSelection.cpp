// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Light.h>
#include <Urho3D/Scene/Scene.h>
#include <Urho3D/Utility/SceneSelection.h>

TEST_CASE("Scene selection keeps the selected objects after load")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* node = scene->CreateChild("Node");
    Component* component = scene->CreateChild("Other")->CreateComponent<Light>();

    SceneSelection source;
    source.SetSelected(node, true);
    source.SetSelected(component, true);

    SceneSelection target;
    target.Load(scene, source.Pack());
    CHECK(target.IsSelected(static_cast<Object*>(node)));
    CHECK(target.IsSelected(static_cast<Object*>(component)));
}

TEST_CASE("Scene selection adds many objects with one notification")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* node = scene->CreateChild("Node");
    Component* component = scene->CreateChild("Other")->CreateComponent<Light>();
    const ea::vector<Object*> objects{scene, node, component};

    SceneSelection single;
    for (Object* object : objects)
        single.SetSelected(object, true);

    SceneSelection batch;
    const unsigned revision = batch.GetRevision();
    batch.AddSelected(objects);

    CHECK(batch.GetRevision() == revision + 1);
    CHECK(batch.Pack() == single.Pack());
    CHECK(batch.GetActiveObject() == single.GetActiveObject());
    CHECK(batch.GetNodes() == single.GetNodes());
    CHECK(batch.GetEffectiveNodesAndScenes() == single.GetEffectiveNodesAndScenes());
}

TEST_CASE("Scene selection drops the components after conversion to nodes")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* node = scene->CreateChild("Node");
    Component* component = node->CreateComponent<Light>();

    SceneSelection selection;
    selection.SetSelected(component, true);
    selection.ConvertToNodes();

    CHECK_FALSE(selection.IsSelected(static_cast<Object*>(component)));
    CHECK(selection.IsSelected(static_cast<Object*>(node)));
    CHECK(selection.GetActiveObject() == node);
}
