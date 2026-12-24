// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#if URHO3D_IK

#include <Urho3D/Graphics/DebugRenderer.h>
#include <Urho3D/IK/IKIdentitySolver.h>
#include <Urho3D/IK/IKSolver.h>
#include <Urho3D/Scene/Scene.h>

namespace
{

/// Add a child node with a bone and a target, and a component that moves the bone to the target.
IKIdentitySolver* AddIdentitySolver(Node* parent, const ea::string& bone)
{
    Node* holder = parent->CreateChild(bone + "Holder");
    holder->CreateChild(bone);
    holder->CreateChild(bone + "Target")->SetPosition({0.0f, 1.0f, 0.0f});

    auto component = holder->CreateComponent<IKIdentitySolver>();
    component->SetTargetName(bone + "Target");
    component->SetBoneName(bone);
    return component;
}

Vector3 SolveBone(IKSolver* solver, Node* bone)
{
    bone->SetPosition(Vector3::ZERO);
    solver->Solve(1.0f / 60.0f);
    return bone->GetPosition();
}

} // namespace

TEST_CASE("IKSolver follows the components of child nodes")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* root = scene->CreateChild("Root");
    auto solver = root->CreateComponent<IKSolver>();

    auto first = AddIdentitySolver(root, "First");
    auto second = AddIdentitySolver(root, "Second");
    SharedPtr<Node> firstHolder{first->GetNode()};
    Node* firstBone = firstHolder->GetChild("First");
    Node* secondBone = second->GetNode()->GetChild("Second");

    CHECK(SolveBone(solver, firstBone).Equals({0.0f, 1.0f, 0.0f}));

    // An attribute change of a child component rebuilds the chains.
    first->SetBoneName("Missing");
    CHECK(SolveBone(solver, firstBone).Equals(Vector3::ZERO));
    first->SetBoneName("First");
    CHECK(SolveBone(solver, firstBone).Equals({0.0f, 1.0f, 0.0f}));

    // Removal of a component.
    second->Remove();
    CHECK(SolveBone(solver, firstBone).Equals({0.0f, 1.0f, 0.0f}));
    CHECK(SolveBone(solver, secondBone).Equals(Vector3::ZERO));

    // Removal of a child node that stays alive.
    firstHolder->Remove();
    CHECK(SolveBone(solver, firstBone).Equals(Vector3::ZERO));

    scene->Clear();
}

// Debug geometry reads the chains. A memory checker finds a read of a destroyed node.
TEST_CASE("IKSolver keeps the chains valid after a failed rebuild")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto debug = scene->CreateComponent<DebugRenderer>();
    Node* root = scene->CreateChild("Root");
    auto solver = root->CreateComponent<IKSolver>();

    auto first = AddIdentitySolver(root, "First");
    auto second = AddIdentitySolver(root, "Second");
    solver->Solve(1.0f / 60.0f);

    first->SetBoneName("Missing");
    solver->Solve(1.0f / 60.0f);
    CHECK(solver->GetNodeData(second->GetNode()->GetChild("Second")) == nullptr);
    first->DrawDebugGeometry(debug, false);
    second->DrawDebugGeometry(debug, false);

    // Removal of the IKSolver.
    solver->Remove();
    first->DrawDebugGeometry(debug, false);
    second->DrawDebugGeometry(debug, false);
}

#endif
