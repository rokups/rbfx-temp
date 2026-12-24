// Copyright (c) 2021-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once

#include "Urho3D/Particles/Nodes/NormalizedEffectTime.h"

namespace Urho3D
{
class ParticleGraphSystem;

namespace ParticleGraphNodes
{

class NormalizedEffectTimeInstance final : public NormalizedEffectTime::InstanceBase
{
public:
    void operator()(const UpdateContext& context, unsigned numParticles, const SparseSpan<float>& pin0)
    {
        const float duration = GetLayer()->GetDuration();
        const float value = GetLayer()->IsLoop() ? fmodf(context.time_, duration) / duration : Min(context.time_ / duration, 1.0f);
        for (unsigned i = 0; i < numParticles; ++i)
        {
            pin0[i] = value;
        }
    }
};

} // namespace ParticleGraphNodes

} // namespace Urho3D
