// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Physics/Constraint.h>
#include <Urho3D/Physics/RigidBody.h>
#include <Urho3D/Scene/Scene.h>

#include <Bullet/BulletDynamics/ConstraintSolver/btHingeConstraint.h>

TEST_CASE("Detached constraint accepts settings")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto constraint = MakeShared<Constraint>(context);

    constraint->SetConstraintType(CONSTRAINT_HINGE);
    constraint->SetDisableCollision(true);
    constraint->SetOtherBody(nullptr);
    CHECK(constraint->GetConstraintType() == CONSTRAINT_HINGE);
}

TEST_CASE("Constraint ERP and CFM return to the default")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* node = scene->CreateChild("Hinge");
    node->CreateComponent<RigidBody>()->SetMass(1.0f);
    auto constraint = node->CreateComponent<Constraint>();
    constraint->SetConstraintType(CONSTRAINT_HINGE);
    const auto getHinge = [&] { return static_cast<btHingeConstraint*>(constraint->GetConstraint()); };
    const int defaultFlags = getHinge()->getFlags();

    constraint->SetERP(0.5f);
    constraint->SetCFM(0.5f);
    CHECK(getHinge()->getFlags() != defaultFlags);
    constraint->SetERP(0.0f);
    constraint->SetCFM(0.0f);
    CHECK(getHinge()->getFlags() == defaultFlags);
}
