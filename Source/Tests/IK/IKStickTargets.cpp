// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#if URHO3D_IK

#include <Urho3D/IK/IKSolver.h>
#include <Urho3D/IK/IKStickTargets.h>
#include <Urho3D/Scene/Scene.h>

TEST_CASE("IKStickTargets recovers the targets in turn")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* root = scene->CreateChild("Root");
    const StringVector names{"Foot0", "Foot1", "Foot2"};
    ea::vector<Node*> feet;
    for (const ea::string& name : names)
        feet.push_back(root->CreateChild(name));

    auto solver = root->CreateComponent<IKSolver>();
    auto stick = root->CreateComponent<IKStickTargets>();
    stick->SetTargetNames(names);
    stick->SetMaxSimultaneousRecoveries(1);
    stick->SetRecoverTime(0.1f);
    stick->SetTimeThreshold(0.0f);
    solver->Solve(0.1f);

    // All targets move away in each step. A recovered target is at its new place.
    ea::vector<unsigned> recovered;
    for (int step = 1; step <= 7; ++step)
    {
        const Vector3 desired{static_cast<float>(step), 0.0f, 0.0f};
        for (Node* foot : feet)
            foot->SetPosition(desired);
        solver->Solve(0.1f);
        for (unsigned i = 0; i < feet.size(); ++i)
        {
            if (feet[i]->GetPosition().Equals(desired))
                recovered.push_back(i);
        }
    }
    CHECK(recovered == ea::vector<unsigned>{0, 1, 2, 0, 1, 2});
}

TEST_CASE("IKStickTargets ignores the sign of the rotation quaternion")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* root = scene->CreateChild("Root");
    Node* foot = root->CreateChild("Foot");
    auto solver = root->CreateComponent<IKSolver>();
    auto stick = root->CreateComponent<IKStickTargets>();
    stick->SetTargetNames({"Foot"});
    stick->SetTimeThreshold(0.0f);
    solver->Solve(0.1f);

    for (int step = 0; step < 3; ++step)
    {
        foot->SetPosition({0.001f, 0.0f, 0.0f});
        foot->SetRotation(Quaternion{-1.0f, 0.0f, 0.0f, 0.0f});
        solver->Solve(0.1f);
    }
    CHECK(foot->GetPosition().Equals(Vector3::ZERO, 0.00001f));
}

#endif
