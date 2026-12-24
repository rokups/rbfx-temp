// Copyright (c) 2021-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once

#include "Urho3D/Particles/Nodes/ApplyForce.h"
#include "Urho3D/Math/Ray.h"
#include "Urho3D/Physics/PhysicsWorldBase.h"
#include "Urho3D/Scene/Node.h"
#include "Urho3D/Scene/Scene.h"

namespace Urho3D
{
class ParticleGraphSystem;

namespace ParticleGraphNodes
{

class BounceInstance final : public Bounce::InstanceBase
{
public:
    void RayCastAndBounce(
        const UpdateContext& context, Node* node, PhysicsWorldBase* physics, Vector3& pos, Vector3& velocity);

    void operator()(const UpdateContext& context, unsigned numParticles, const SparseSpan<Vector3>& pin0,
        const SparseSpan<Vector3>& pin1, const SparseSpan<Vector3>& pin2, const SparseSpan<Vector3>& pin3)
    {
        auto node = GetNode();
        auto scene = GetScene();
        auto physics = scene ? scene->GetDerivedComponent<PhysicsWorldBase>() : nullptr;
        for (unsigned i = 0; i < numParticles; ++i)
        {
            pin2[i] = pin0[i];
            pin3[i] = pin1[i];
            RayCastAndBounce(context, node, physics, pin2[i], pin3[i]);
        }
    }
};

inline void BounceInstance::RayCastAndBounce(
    const UpdateContext& context, Node* node, PhysicsWorldBase* physics, Vector3& pos,
    Vector3& velocity)
{
    if (physics)
    {
        auto bounce = static_cast<Bounce*>(GetGraphNode());

        // The position and the velocity are in the local space of the emitter.
        const Matrix3x4& localToWorld = node->GetWorldTransform();
        // An emitter with zero scale has no inverse transform.
        if (localToWorld.Determinant() == 0.0f)
            return;
        const Matrix3x4 worldToLocal = localToWorld.Inverse();
        Vector3 worldVelocity = localToWorld * Vector4(velocity, 0.0f);

        const auto gravity = physics->GetGravity();
        worldVelocity += gravity * context.timeStep_;
        PhysicsRaycastResult res;
        Vector3 offset = worldVelocity * context.timeStep_;

        auto distance = offset.Length();
        if (distance > 1e-6f)
        {
            auto wp = localToWorld * pos;
            const float radius = 0.1f;
            physics->SphereCast(res, Ray(wp, offset * (1.0f / distance)), radius, distance);
            if (res.body_)
            {
                wp = wp.Lerp(res.position_, 0.99f);
                pos = worldToLocal * wp;
                const auto bounceScale = (1.0f + bounce->GetBounceFactor()) * worldVelocity.DotProduct(res.normal_);
                worldVelocity -= res.normal_ * bounceScale;
                if (bounce->GetDampen() > 0.0f)
                {
                    worldVelocity *= (1.0f - bounce->GetDampen());
                }
            }
            else
            {
                pos += worldToLocal * Vector4(offset, 0.0f);
            }
        }
        velocity = worldToLocal * Vector4(worldVelocity, 0.0f);
        return;
    }
    pos += velocity * context.timeStep_;
}

} // namespace ParticleGraphNodes

} // namespace Urho3D
