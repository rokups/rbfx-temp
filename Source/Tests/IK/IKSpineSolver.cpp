// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#if URHO3D_IK

#include <Urho3D/IK/IKSolver.h>
#include <Urho3D/IK/IKSpineSolver.h>
#include <Urho3D/Scene/Scene.h>

TEST_CASE("IKSpineSolver drops a removed twist target")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* root = scene->CreateChild("Root");
    Node* bone0 = root->CreateChild("Bone0");
    Node* bone1 = bone0->CreateChild("Bone1");
    bone1->SetPosition({0.0f, 1.0f, 0.0f});
    Node* bone2 = bone1->CreateChild("Bone2");
    bone2->SetPosition({0.0f, 1.0f, 0.0f});
    root->CreateChild("Target")->SetPosition({0.0f, 2.0f, 0.0f});
    root->CreateChild("Twist")->SetRotation({90.0f, Vector3::UP});

    auto solver = root->CreateComponent<IKSolver>();
    auto spine = root->CreateComponent<IKSpineSolver>();
    spine->SetBoneNames({"Bone0", "Bone1", "Bone2"});
    spine->SetTargetName("Target");
    spine->SetTwistTargetName("Twist");

    solver->Solve(1.0f / 60.0f);
    CHECK_FALSE(bone1->GetWorldDirection().Equals(Vector3::FORWARD, 0.001f));

    bone0->SetRotation(Quaternion::IDENTITY);
    bone1->SetRotation(Quaternion::IDENTITY);
    bone2->SetRotation(Quaternion::IDENTITY);
    spine->SetTwistTargetName("");
    solver->Solve(1.0f / 60.0f);
    CHECK(bone1->GetWorldDirection().Equals(Vector3::FORWARD, 0.001f));
}

#endif
