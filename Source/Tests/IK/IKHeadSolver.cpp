// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#if URHO3D_IK

#include <Urho3D/IK/IKHeadSolver.h>
#include <Urho3D/IK/IKSolver.h>
#include <Urho3D/Scene/Scene.h>

namespace
{

IKHeadSolver* CreateHead(Node* root)
{
    Node* neck = root->CreateChild("Neck");
    neck->SetPosition({0.0f, 1.0f, 0.0f});
    neck->CreateChild("Head")->SetPosition({0.0f, 0.5f, 0.0f});
    root->CreateChild("Target")->SetPosition({0.0f, 2.0f, 0.0f});

    auto head = root->CreateComponent<IKHeadSolver>();
    head->SetNeckBoneName("Neck");
    head->SetHeadBoneName("Head");
    head->SetTargetName("Target");
    return head;
}

} // namespace

TEST_CASE("IKHeadSolver applies a new eye direction")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* root = scene->CreateChild("Root");
    auto solver = root->CreateComponent<IKSolver>();
    auto head = CreateHead(root);
    head->SetPositionWeight(0.0f);
    Node* headBone = root->GetChild("Head", true);

    solver->Solve(1.0f / 60.0f);
    CHECK(headBone->GetWorldDirection().Equals(Vector3::FORWARD));

    head->SetEyeDirection(Vector3::RIGHT);
    solver->Solve(1.0f / 60.0f);
    CHECK((headBone->GetWorldRotation() * Vector3::RIGHT).Equals(Vector3::FORWARD));
}

// A rebuild takes the current pose as the original pose. A weight must not cause it.
TEST_CASE("IKHeadSolver keeps the original pose when a weight attribute changes")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* root = scene->CreateChild("Root");
    auto solver = root->CreateComponent<IKSolver>();
    auto head = CreateHead(root);
    head->SetPositionWeight(0.0f);
    head->SetDirectionWeight(0.0f);
    head->SetRotationWeight(1.0f);
    root->GetChild("Target")->SetRotation({90.0f, Vector3::UP});
    Node* headBone = root->GetChild("Head", true);

    solver->Solve(1.0f / 60.0f);
    CHECK(headBone->GetWorldDirection().Equals(Vector3::RIGHT));

    head->SetAttribute("Rotation Weight", 1.0f);
    head->ApplyAttributes();
    solver->Solve(1.0f / 60.0f);
    CHECK(headBone->GetWorldDirection().Equals(Vector3::RIGHT));
}

#endif
