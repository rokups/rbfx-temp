// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#if URHO3D_IK

#include <Urho3D/IK/IKLimbSolver.h>
#include <Urho3D/IK/IKSolver.h>
#include <Urho3D/Scene/Scene.h>

// The root bone is a direct child, thus the frame of reference is the node of the component.
TEST_CASE("IKLimbSolver gives the same local pose for each rotation of the character")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);

    const auto solve = [&](const Quaternion& rotation)
    {
        Node* root = scene->CreateChild("Root");
        root->SetRotation(rotation);
        root->SetPosition({1.0f, 2.0f, 3.0f});
        Node* thigh = root->CreateChild("Thigh");
        thigh->SetPosition({0.0f, 2.0f, 0.0f});
        Node* knee = thigh->CreateChild("Knee");
        knee->SetPosition({0.0f, -1.0f, 0.1f});
        Node* foot = knee->CreateChild("Foot");
        foot->SetPosition({0.0f, -1.0f, -0.1f});
        root->CreateChild("Target")->SetPosition({0.0f, 0.5f, 0.3f});

        auto solver = root->CreateComponent<IKSolver>();
        auto limb = root->CreateComponent<IKLimbSolver>();
        limb->SetFirstBoneName("Thigh");
        limb->SetSecondBoneName("Knee");
        limb->SetThirdBoneName("Foot");
        limb->SetTargetName("Target");
        solver->Solve(1.0f / 60.0f);

        const Vector3 kneePosition = root->WorldToLocal(knee->GetWorldPosition());
        const Vector3 footPosition = root->WorldToLocal(foot->GetWorldPosition());
        root->Remove();
        return ea::make_pair(kneePosition, footPosition);
    };

    const auto [knee, foot] = solve(Quaternion::IDENTITY);
    const auto [rotatedKnee, rotatedFoot] = solve(Quaternion{110.0f, Vector3::UP});
    CHECK(foot.Equals({0.0f, 0.5f, 0.3f}, 0.001f));
    CHECK(rotatedKnee.Equals(knee, 0.001f));
    CHECK(rotatedFoot.Equals(foot, 0.001f));
}

#endif
