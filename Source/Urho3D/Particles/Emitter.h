// Copyright (c) 2021-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once

#include "Urho3D/Particles/ParticleGraphNode.h"
#include "Urho3D/Particles/Helpers.h"

namespace Urho3D
{

class ParticleGraphSystem;

namespace ParticleGraphNodes
{

enum class EmitFrom
{
    Base,
    Volume,
    Surface,
    Edge,
    Vertex,
};

const char** GetEmitFromNames();

/// Return a random distance from the center for a uniform density in the shell between 1 - thickness and 1.
URHO3D_API float RandomShellRadius(float thickness);

} // namespace ParticleGraphNodes

} // namespace Urho3D
