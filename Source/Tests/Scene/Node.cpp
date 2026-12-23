// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"
#include "../SceneUtils.h"
#include <Urho3D/Graphics/StaticModel.h>
#include <Urho3D/Graphics/AnimatedModel.h>
#include <Urho3D/IO/MemoryBuffer.h>
#include <Urho3D/IO/VectorBuffer.h>
#include <Urho3D/Physics/PhysicsWorld.h>
#include <Urho3D/Physics/RigidBody.h>

TEST_CASE("Load node from XML node file")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);

    auto child = scene->CreateChild("Child");

    XMLFile file(context);
    auto nodeElement = file.GetOrCreateRoot("node");
    auto constraint2Attr = nodeElement.CreateChild("attribute");
    constraint2Attr.SetAttribute("name", "Name");
    constraint2Attr.SetAttribute("value", "NodeName");
    auto componentElement = nodeElement.CreateChild("component");
    componentElement.SetAttribute("type", "StaticModel");

    child->LoadXML(nodeElement);

    CHECK(child->GetName() == "NodeName");
    CHECK(child->GetComponent<StaticModel>());
};

TEST_CASE("Test FindComponent")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);

    auto root = scene->CreateChild("Root");
    auto parent = root->CreateChild("Parent");
    auto node = parent->CreateChild("Node");
    auto child = node->CreateChild("Child");
    auto grandChild = child->CreateChild("GrandChild");

    auto rootComponent = root->CreateComponent<AnimatedModel>();
    auto parentComponent = parent->CreateComponent<StaticModel>();
    auto nodeComponent = node->CreateComponent<StaticModel>();
    auto childComponent = child->CreateComponent<StaticModel>();
    auto grandChildComponent = grandChild->CreateComponent<AnimatedModel>();

    CHECK(node->FindComponent<StaticModel>(ComponentSearchFlag::Self) == nodeComponent);
    CHECK(node->FindComponent<Drawable>(ComponentSearchFlag::SelfDerived) == nodeComponent);
    CHECK(node->FindComponent<StaticModel>(ComponentSearchFlag::Parent) == parentComponent);
    CHECK(node->FindComponent<Drawable>(ComponentSearchFlag::ParentRecursive | ComponentSearchFlag::Derived) == parentComponent);
    CHECK(node->FindComponent<AnimatedModel>(ComponentSearchFlag::ParentRecursive) == rootComponent);
    CHECK(node->FindComponent<StaticModel>(ComponentSearchFlag::Children) == childComponent);
    CHECK(node->FindComponent<Drawable>(ComponentSearchFlag::Children | ComponentSearchFlag::Derived) == childComponent);
    CHECK(node->FindComponent<AnimatedModel>(ComponentSearchFlag::ChildrenRecursive) == grandChildComponent);
};

TEST_CASE("Test FindComponents")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);

    auto root = scene->CreateChild("Root");
    auto parent = root->CreateChild("Parent");
    auto node = parent->CreateChild("Node");
    auto child = node->CreateChild("Child");
    auto grandChild = child->CreateChild("GrandChild");

    auto rootComponent = root->CreateComponent<AnimatedModel>();
    auto parentComponent = parent->CreateComponent<StaticModel>();
    auto nodeComponent = node->CreateComponent<StaticModel>();
    auto childComponent = child->CreateComponent<StaticModel>();
    auto grandChildComponent = grandChild->CreateComponent<AnimatedModel>();

    ea::vector<Component*> dest;
    node->FindComponents(dest, StaticModel::TypeId, ComponentSearchFlag::Self);
    CHECK(dest == ea::vector<Component*>{nodeComponent});

    node->FindComponents(dest, Drawable::TypeId, ComponentSearchFlag::SelfDerived);
    CHECK(dest == ea::vector<Component*>{nodeComponent});

    node->FindComponents(dest, StaticModel::TypeId, ComponentSearchFlag::Parent);
    CHECK(dest == ea::vector<Component*>{parentComponent});

    node->FindComponents(dest, StaticModel::TypeId, ComponentSearchFlag::ParentRecursive);
    CHECK(dest == ea::vector<Component*>{parentComponent});

    node->FindComponents(dest, StaticModel::TypeId, ComponentSearchFlag::ParentRecursive | ComponentSearchFlag::Derived);
    CHECK(dest == ea::vector<Component*>{parentComponent, rootComponent});

    node->FindComponents(dest, StaticModel::TypeId, ComponentSearchFlag::Self | ComponentSearchFlag::ParentRecursive);
    CHECK(dest == ea::vector<Component*>{nodeComponent, parentComponent});

    node->FindComponents(dest, Drawable::TypeId, ComponentSearchFlag::Self | ComponentSearchFlag::ParentRecursive | ComponentSearchFlag::Derived);
    CHECK(dest == ea::vector<Component*>{nodeComponent, parentComponent, rootComponent});

    node->FindComponents(dest, StaticModel::TypeId, ComponentSearchFlag::Children);
    CHECK(dest == ea::vector<Component*>{childComponent});

    node->FindComponents(dest, StaticModel::TypeId, ComponentSearchFlag::ChildrenRecursive);
    CHECK(dest == ea::vector<Component*>{childComponent});

    node->FindComponents(dest, StaticModel::TypeId, ComponentSearchFlag::ChildrenRecursive | ComponentSearchFlag::Derived);
    CHECK(dest == ea::vector<Component*>{childComponent, grandChildComponent});

    node->FindComponents(dest, StaticModel::TypeId,
        ComponentSearchFlag::SelfOrChildrenRecursiveDerived);
    CHECK(dest == ea::vector<Component*>{nodeComponent, childComponent, grandChildComponent});
};


TEST_CASE("Test FindComponents<T>")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);

    auto root = scene->CreateChild("Root");
    auto parent = root->CreateChild("Parent");
    auto node = parent->CreateChild("Node");
    auto child = node->CreateChild("Child");
    auto grandChild = child->CreateChild("GrandChild");

    auto rootComponent = root->CreateComponent<AnimatedModel>();
    auto parentComponent = parent->CreateComponent<StaticModel>();
    auto nodeComponent = node->CreateComponent<StaticModel>();
    auto childComponent = child->CreateComponent<StaticModel>();
    auto grandChildComponent = grandChild->CreateComponent<AnimatedModel>();

    ea::vector<Component*> dest;
    node->FindComponents<StaticModel>(dest, ComponentSearchFlag::Self);
    CHECK(dest == ea::vector<Component*>{nodeComponent});

    node->FindComponents<Drawable>(dest, ComponentSearchFlag::SelfDerived);
    CHECK(dest == ea::vector<Component*>{nodeComponent});

    node->FindComponents<StaticModel>(dest, ComponentSearchFlag::Parent);
    CHECK(dest == ea::vector<Component*>{parentComponent});

    node->FindComponents<StaticModel>(dest, ComponentSearchFlag::ParentRecursive);
    CHECK(dest == ea::vector<Component*>{parentComponent});

    node->FindComponents<StaticModel>(dest, ComponentSearchFlag::ParentRecursive | ComponentSearchFlag::Derived);
    CHECK(dest == ea::vector<Component*>{parentComponent, rootComponent});

    node->FindComponents<StaticModel>(dest, ComponentSearchFlag::Self | ComponentSearchFlag::ParentRecursive);
    CHECK(dest == ea::vector<Component*>{nodeComponent, parentComponent});

    node->FindComponents<Drawable>(dest, ComponentSearchFlag::Self | ComponentSearchFlag::ParentRecursive | ComponentSearchFlag::Derived);
    CHECK(dest == ea::vector<Component*>{nodeComponent, parentComponent, rootComponent});

    node->FindComponents<StaticModel>(dest, ComponentSearchFlag::Children);
    CHECK(dest == ea::vector<Component*>{childComponent});

    node->FindComponents<StaticModel>(dest, ComponentSearchFlag::ChildrenRecursive);
    CHECK(dest == ea::vector<Component*>{childComponent});

    node->FindComponents<StaticModel>(dest, ComponentSearchFlag::ChildrenRecursive | ComponentSearchFlag::Derived);
    CHECK(dest == ea::vector<Component*>{childComponent, grandChildComponent});

    node->FindComponents<StaticModel>(dest, ComponentSearchFlag::Self | ComponentSearchFlag::ChildrenRecursive | ComponentSearchFlag::Derived);
    CHECK(dest == ea::vector<Component*>{nodeComponent, childComponent, grandChildComponent});
};

TEST_CASE("Test FindComponents<WeakPtr<T>>")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);

    auto node = scene->CreateChild("Root");

    auto nodeComponent = node->CreateComponent<StaticModel>();

    {
        ea::vector<WeakPtr<Component>> dest;
        node->FindComponents<StaticModel>(dest, ComponentSearchFlag::Self);
        CHECK(dest == ea::vector<WeakPtr<Component>>{WeakPtr<Component>(nodeComponent)});
    }
    {
        ea::vector<WeakPtr<StaticModel>> dest;
        node->FindComponents<StaticModel>(dest, ComponentSearchFlag::Self);
        CHECK(dest == ea::vector<WeakPtr<StaticModel>>{WeakPtr<StaticModel>(nodeComponent)});
    }
};

TEST_CASE("Rejected SetParent does not move the node")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* node = scene->CreateChild("Node");
    node->SetPosition(Vector3{1.0f, 2.0f, 3.0f});
    Node* child = node->CreateChild("Child");
    child->SetPosition(Vector3{10.0f, 0.0f, 0.0f});

    node->SetParent(child);
    node->SetParent(node);

    CHECK(node->GetParent() == scene);
    CHECK(node->GetPosition() == Vector3{1.0f, 2.0f, 3.0f});
}

namespace
{

class SelfRemovingComponent : public Component
{
    URHO3D_OBJECT(SelfRemovingComponent, Component);

public:
    using Component::Component;
    static void RegisterObject(Context* context) { context->AddFactoryReflection<SelfRemovingComponent>(); }

    void OnSetEnabled() override
    {
        for (unsigned i = 0; i < 32; ++i)
            GetNode()->CreateComponent<StaticModel>();
        Remove();
    }
};

} // namespace

TEST_CASE("Component list may change while node is enabled or disabled")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto guard = Tests::MakeScopedReflection<Tests::RegisterObject<SelfRemovingComponent>>(context);
    auto scene = MakeShared<Scene>(context);

    auto node = scene->CreateChild("Node");
    node->CreateComponent<SelfRemovingComponent>();
    node->CreateComponent<SelfRemovingComponent>();

    node->SetEnabled(false);

    CHECK_FALSE(node->HasComponent<SelfRemovingComponent>());
    CHECK(node->GetNumComponents() == 64);
}

TEST_CASE("Node is not cloned into itself or its descendant")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* node = scene->CreateChild("Node");
    Node* child = node->CreateChild("Child");

    CHECK(!node->Clone(node));
    CHECK(!node->Clone(child));
    CHECK(node->GetNumChildren() == 1);
}

TEST_CASE("Node list helpers remove duplicates and descendants")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* node = scene->CreateChild("Node");
    Node* child = node->CreateChild("Child")->CreateChild("Grandchild");
    Node* other = scene->CreateChild("Other");
    Component* first = child->CreateComponent<StaticModel>();
    Component* second = child->CreateComponent<StaticModel>();

    CHECK(Node::GetNodes({first, second}) == ea::vector<Node*>{child});
    CHECK(Node::GetParentNodes({child, other, node}) == ea::vector<Node*>{other, node});
}

TEST_CASE("Truncated binary node is not loaded")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto source = MakeShared<Node>(context);
    source->CreateChild("Child");

    VectorBuffer data;
    REQUIRE(source->Save(data));

    // Cut the only child off, the child count stays
    VectorBuffer childData;
    REQUIRE(source->GetChild(0u)->Save(childData));
    MemoryBuffer truncated(data.GetData(), data.GetSize() - childData.GetSize());

    auto dest = MakeShared<Node>(context);
    CHECK(!dest->Load(truncated));
    CHECK(dest->GetNumChildren() == 0);
}

TEST_CASE("Node Scale and ScaleAround prevent zero scale and notify listeners last")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    scene->CreateComponent<PhysicsWorld>();
    auto node = scene->CreateChild("Node");
    auto body = node->CreateComponent<RigidBody>();
    body->SetMass(1.0f);

    node->Scale(0.0f);
    CHECK(node->GetScale().x_ != 0.0f);

    node->SetTransform(Vector3::RIGHT, Quaternion(90.0f, Vector3::UP), Vector3::ONE);
    node->ScaleAround(Vector3::ZERO, Vector3(2.0f, 1.0f, 1.0f), TS_PARENT);
    CHECK(node->GetPosition().Equals(Vector3(2.0f, 0.0f, 0.0f)));
    // The body reads the world transform during the change
    CHECK(node->GetWorldPosition().Equals(Vector3(2.0f, 0.0f, 0.0f)));
    CHECK(body->GetPosition().Equals(Vector3(2.0f, 0.0f, 0.0f)));

    node->ScaleAround(Vector3::ZERO, Vector3::ZERO, TS_PARENT);
    CHECK(node->GetScale().x_ != 0.0f);
}
