// Copyright (c) 2008-2022 the Urho3D project.
// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "Urho3D/Precompiled.h"

#include "Urho3D/Core/Context.h"
#include "Urho3D/Physics2D/ConstraintGear2D.h"
#include "Urho3D/Physics2D/PhysicsUtils2D.h"
#include "Urho3D/Physics2D/RigidBody2D.h"
#include "Urho3D/Scene/Scene.h"

#include "Urho3D/DebugNew.h"

namespace Urho3D
{

ConstraintGear2D::ConstraintGear2D(Context* context) :
    Constraint2D(context)
{
}

ConstraintGear2D::~ConstraintGear2D() = default;

void ConstraintGear2D::RegisterObject(Context* context)
{
    context->AddFactoryReflection<ConstraintGear2D>(Category_Physics2D);

    URHO3D_ACCESSOR_ATTRIBUTE("Is Enabled", IsEnabled, SetEnabled, bool, true, AM_DEFAULT);
    URHO3D_ACCESSOR_ATTRIBUTE("Ratio", GetRatio, SetRatio, float, 1.0f, AM_DEFAULT);
    URHO3D_COPY_BASE_ATTRIBUTES(Constraint2D);
    // Keep new attributes last: binary files store the values by position
    URHO3D_ATTRIBUTE_EX("Owner Constraint ID", unsigned, ownerConstraintID_, MarkConstraintIDsDirty, 0, AM_DEFAULT | AM_COMPONENTID);
    URHO3D_ATTRIBUTE_EX("Other Constraint ID", unsigned, otherConstraintID_, MarkConstraintIDsDirty, 0, AM_DEFAULT | AM_COMPONENTID);
}

void ConstraintGear2D::ApplyAttributes()
{
    Constraint2D::ApplyAttributes();

    Scene* scene = GetScene();
    if (constraintIDsDirty_ && scene)
    {
        // Copy both IDs first: each setter writes its own ID
        const unsigned ownerID = ownerConstraintID_;
        const unsigned otherID = otherConstraintID_;
        SetOwnerConstraint(dynamic_cast<Constraint2D*>(scene->GetComponent(ownerID)));
        SetOtherConstraint(dynamic_cast<Constraint2D*>(scene->GetComponent(otherID)));
        constraintIDsDirty_ = false;
    }
}

void ConstraintGear2D::SetOwnerConstraint(Constraint2D* constraint)
{
    if (constraint == ownerConstraint_)
        return;

    if (ownerConstraint_)
        ownerConstraint_->SetAttachedConstraint(nullptr);

    ownerConstraint_ = constraint;
    ownerConstraintID_ = constraint ? constraint->GetID() : 0;

    if (ownerConstraint_)
        ownerConstraint_->SetAttachedConstraint(this);

    RecreateJoint();
}

void ConstraintGear2D::SetOtherConstraint(Constraint2D* constraint)
{
    WeakPtr<Constraint2D> constraintPtr(constraint);
    if (constraintPtr == otherConstraint_)
        return;

    if (otherConstraint_)
        otherConstraint_->SetAttachedConstraint(nullptr);

    otherConstraint_ = constraintPtr;
    otherConstraintID_ = constraint ? constraint->GetID() : 0;

    if (otherConstraint_)
        otherConstraint_->SetAttachedConstraint(this);

    RecreateJoint();
}

void ConstraintGear2D::SetRatio(float ratio)
{
    if (ratio == jointDef_.ratio)
        return;

    jointDef_.ratio = ratio;

    if (joint_)
        static_cast<b2GearJoint*>(joint_)->SetRatio(ratio);
    else
        RecreateJoint();
}

b2JointDef* ConstraintGear2D::GetJointDef()
{
    if (!ownerBody_ || !otherBody_)
        return nullptr;

    b2Body* bodyA = ownerBody_->GetBody();
    b2Body* bodyB = otherBody_->GetBody();
    if (!bodyA || !bodyB)
        return nullptr;

    if (!ownerConstraint_ || !otherConstraint_)
        return nullptr;

    b2Joint* jointA = ownerConstraint_->GetJoint();
    b2Joint* jointB = otherConstraint_->GetJoint();
    if (!jointA || !jointB)
        return nullptr;

    // Box2D asserts on other joint types, and a loaded ID can point to one
    for (b2Joint* joint : {jointA, jointB})
    {
        if (joint->GetType() != e_revoluteJoint && joint->GetType() != e_prismaticJoint)
            return nullptr;
    }

    InitializeJointDef(&jointDef_);
    jointDef_.joint1 = jointA;
    jointDef_.joint2 = jointB;

    return &jointDef_;
}

}
