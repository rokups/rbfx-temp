// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Physics/Constraint.h>

TEST_CASE("Detached constraint accepts settings")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto constraint = MakeShared<Constraint>(context);

    constraint->SetConstraintType(CONSTRAINT_HINGE);
    constraint->SetDisableCollision(true);
    constraint->SetOtherBody(nullptr);
    CHECK(constraint->GetConstraintType() == CONSTRAINT_HINGE);
}
