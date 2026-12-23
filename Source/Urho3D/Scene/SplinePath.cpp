// Copyright (c) 2008-2022 the Urho3D project.
// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "Urho3D/Precompiled.h"

#include "Urho3D/Core/Context.h"
#include "Urho3D/IO/Log.h"
#include "Urho3D/Scene/Scene.h"
#include "Urho3D/Scene/SplinePath.h"

namespace Urho3D
{

extern const char* interpolationModeNames[];

static const StringVector controlPointsStructureElementNames =
{
    "Control Point Count",
    "   NodeID"
};

SplinePath::SplinePath(Context* context) :
    Component(context),
    spline_(BEZIER_CURVE),
    speed_(1.f),
    elapsedTime_(0.f),
    traveled_(0.f),
    length_(0.f),
    dirty_(false),
    controlledIdAttr_(0)
{
    UpdateNodeIds();
}

void SplinePath::RegisterObject(Context* context)
{
    context->AddFactoryReflection<SplinePath>(Category_Logic);

    URHO3D_ENUM_ACCESSOR_ATTRIBUTE("Interpolation Mode", GetInterpolationMode, SetInterpolationMode, InterpolationMode,
        interpolationModeNames, BEZIER_CURVE, AM_DEFAULT);
    URHO3D_ATTRIBUTE("Speed", float, speed_, 1.f, AM_DEFAULT);
    URHO3D_ATTRIBUTE("Traveled", float, traveled_, 0.f, AM_DEFAULT | AM_NOEDIT);
    URHO3D_ATTRIBUTE("Elapsed Time", float, elapsedTime_, 0.f, AM_DEFAULT | AM_NOEDIT);
    URHO3D_ACCESSOR_ATTRIBUTE("Controlled", GetControlledIdAttr, SetControlledIdAttr, unsigned, 0, AM_DEFAULT | AM_NODEID);
    URHO3D_ACCESSOR_ATTRIBUTE("Control Points", GetControlPointIdsAttr, SetControlPointIdsAttr,
        VariantVector, Variant::emptyVariantVector, AM_DEFAULT | AM_NODEIDVECTOR)
        .SetMetadata(AttributeMetadata::VectorStructElements, controlPointsStructureElementNames);
}

void SplinePath::ApplyAttributes()
{
    if (!dirty_)
        return;

    // Remove all old instance nodes before searching for new. Can not call RemoveAllInstances() as that would modify
    // the ID list on its own
    for (unsigned i = 0; i < controlPoints_.size(); ++i)
    {
        Node* node = controlPoints_[i];
        if (node)
            node->RemoveListener(this);
    }

    controlPoints_.clear();

    Scene* scene = GetScene();

    if (scene)
    {
        // The first index stores the number of IDs redundantly. This is for editing
        for (unsigned i = 1; i < controlPointIdsAttr_.size(); ++i)
        {
            Node* node = scene->GetNode(controlPointIdsAttr_[i].GetUInt());
            if (node)
            {
                WeakPtr<Node> controlPoint(node);
                node->AddListener(this);
                controlPoints_.push_back(controlPoint);
            }
        }

        controlledNode_ = scene->GetNode(controlledIdAttr_);
    }

    UpdateKnots();
    dirty_ = false;
}

void SplinePath::DrawDebugGeometry(DebugRenderer* debug, bool /*depthTest*/)
{
    if (debug && node_ && IsEnabledEffective())
    {
        if (spline_.GetKnots().size() > 1)
        {
            Vector3 a = spline_.GetPoint(0.f).GetVector3();
            for (auto i = 1; i <= 100; ++i)
            {
                Vector3 b = spline_.GetPoint(i / 100.f).GetVector3();
                debug->AddLine(a, b, Color::GREEN);
                a = b;
            }
        }

        for (auto i = controlPoints_.begin(); i != controlPoints_.end(); ++i)
            debug->AddNode(i->Get());

        if (controlledNode_)
            debug->AddNode(controlledNode_.Get());
    }
}

void SplinePath::AddControlPoint(Node* point, unsigned index)
{
    if (!point)
        return;

    WeakPtr<Node> controlPoint(point);

    point->AddListener(this);
    controlPoints_.insert_at(index, controlPoint);

    UpdateNodeIds();
    UpdateKnots();
}

void SplinePath::RemoveControlPoint(Node* point)
{
    if (!point)
        return;

    WeakPtr<Node> controlPoint(point);

    point->RemoveListener(this);

    for (unsigned i = 0; i < controlPoints_.size(); ++i)
    {
        if (controlPoints_[i] == controlPoint.Get())
        {
            controlPoints_.erase_at(i);
            break;
        }
    }

    UpdateNodeIds();
    UpdateKnots();
}

void SplinePath::ClearControlPoints()
{
    for (unsigned i = 0; i < controlPoints_.size(); ++i)
    {
        Node* node = controlPoints_[i];
        if (node)
            node->RemoveListener(this);
    }

    controlPoints_.clear();
    spline_.Clear();

    UpdateNodeIds();
    lengthDirty_ = true;
}

void SplinePath::SetControlledNode(Node* controlled)
{
    if (controlled)
    {
        controlledNode_ = WeakPtr<Node>(controlled);
        controlledIdAttr_ = controlled->GetID();
    }
}

void SplinePath::SetInterpolationMode(InterpolationMode interpolationMode)
{
    spline_.SetInterpolationMode(interpolationMode);
    lengthDirty_ = true;
}

void SplinePath::SetPosition(float factor)
{
    float t = factor;

    if (t < 0.f)
        t = 0.0f;
    else if (t > 1.0f)
        t = 1.0f;

    traveled_ = t;
    // Move() derives the position from the elapsed time
    if (speed_ != 0.f)
        elapsedTime_ = t * GetLength() / speed_;
}

Vector3 SplinePath::GetPoint(float factor) const
{
    return spline_.GetPoint(factor).GetVector3();
}

void SplinePath::Move(float timeStep)
{
    if (traveled_ >= 1.0f || GetLength() <= 0.0f || !controlledNode_)
        return;

    elapsedTime_ += timeStep;

    // Calculate where we should be on the spline based on length, speed and time. If that is less than the set traveled_ don't move till caught up.
    float distanceCovered = elapsedTime_ * speed_;
    traveled_ = distanceCovered / length_;

    controlledNode_->SetWorldPosition(GetPoint(traveled_));
}

void SplinePath::Reset()
{
    traveled_ = 0.f;
    elapsedTime_ = 0.f;
}

void SplinePath::SetControlPointIdsAttr(const VariantVector& value)
{
    // Just remember the node IDs. They need to go through the SceneResolver, and we actually find the nodes during
    // ApplyAttributes()
    if (value.size())
    {
        controlPointIdsAttr_.clear();

        unsigned index = 0;
        unsigned numInstances = value[index++].GetUInt();
        // Prevent crash on entering negative value in the editor
        if (numInstances > M_MAX_INT)
            numInstances = 0;

        // The count can exceed the supplied IDs when it is edited, but must not use all memory
        static constexpr unsigned maxAddedPoints = 1024;
        numInstances = ea::min(numInstances, ea::max(value.size() - 1, maxAddedPoints));

        controlPointIdsAttr_.push_back(numInstances);
        while (numInstances--)
        {
            // If vector contains less IDs than should, fill the rest with zeros
            if (index < value.size())
                controlPointIdsAttr_.push_back(value[index++].GetUInt());
            else
                controlPointIdsAttr_.push_back(0);
        }

        dirty_ = true;
    }
    else
    {
        controlPointIdsAttr_.clear();
        controlPointIdsAttr_.push_back(0);

        dirty_ = true;
    }
}

void SplinePath::SetControlledIdAttr(unsigned value)
{
    controlledIdAttr_ = value;

    dirty_ = true;
}

void SplinePath::OnMarkedDirty(Node* point)
{
    UpdateKnots();
}

void SplinePath::OnNodeSetEnabled(Node* point)
{
    UpdateKnots();
}

void SplinePath::UpdateKnots()
{
    // Disabled points have no knot, so knot indices differ from control point indices
    spline_.Clear();
    for (const WeakPtr<Node>& point : controlPoints_)
    {
        if (point && point->IsEnabled())
            spline_.AddKnot(point->GetWorldPosition());
    }

    lengthDirty_ = true;
}

void SplinePath::UpdateNodeIds()
{
    unsigned numInstances = controlPoints_.size();

    controlPointIdsAttr_.clear();
    controlPointIdsAttr_.push_back(numInstances);

    for (unsigned i = 0; i < numInstances; ++i)
    {
        Node* node = controlPoints_[i];
        controlPointIdsAttr_.push_back(node ? node->GetID() : 0);
    }
}

float SplinePath::GetLength() const
{
    if (lengthDirty_)
        CalculateLength();
    return length_;
}

void SplinePath::CalculateLength() const
{
    lengthDirty_ = false;
    length_ = 0.f;
    if (spline_.GetKnots().size() <= 0)
        return;

    Vector3 a = spline_.GetKnot(0).GetVector3();
    for (auto i = 0; i <= 1000; ++i)
    {
        Vector3 b = spline_.GetPoint(i / 1000.f).GetVector3();
        length_ += Abs((a - b).Length());
        a = b;
    }
}

}
