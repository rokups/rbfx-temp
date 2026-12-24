// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#if URHO3D_IK

#include <Urho3D/IK/IKArmSolver.h>
#include <Urho3D/IK/IKSolver.h>
#include <Urho3D/Scene/Scene.h>

TEST_CASE("IKArmSolver keeps the maximum elbow angle at or above the minimum")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* root = scene->CreateChild("Root");
    Node* arm = root->CreateChild("Arm");
    Node* forearm = arm->CreateChild("Forearm");
    forearm->SetPosition({1.0f, 0.0f, 0.1f});
    Node* hand = forearm->CreateChild("Hand");
    hand->SetPosition({1.0f, 0.0f, -0.1f});
    root->CreateChild("Target")->SetPosition({5.0f, 0.0f, 0.0f});

    auto solver = root->CreateComponent<IKSolver>();
    auto armSolver = root->CreateComponent<IKArmSolver>();
    armSolver->SetArmBoneName("Arm");
    armSolver->SetForearmBoneName("Forearm");
    armSolver->SetHandBoneName("Hand");
    armSolver->SetTargetName("Target");
    armSolver->SetMinAngle(90.0f);
    armSolver->SetMaxAngle(30.0f);
    solver->Solve(1.0f / 60.0f);

    // Both bones have the same length, and the elbow is at 90 degrees.
    const float length = forearm->GetPosition().Length();
    CHECK(Equals(hand->GetWorldPosition().Length(), length * Sqrt(2.0f), 0.001f));
}

#endif
