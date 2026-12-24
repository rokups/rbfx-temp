// Copyright (c) 2021-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "Urho3D/Precompiled.h"

#include "Urho3D/Particles/Emitter.h"

#include "Urho3D/Particles/ParticleGraphLayerInstance.h"
#include "Urho3D/Particles/Span.h"
#include "Urho3D/Particles/UpdateContext.h"

namespace Urho3D
{

namespace ParticleGraphNodes
{

namespace
{

const char* emitFromNames[]{"Base", "Volume", "Surface", "Edge", "Vertex", nullptr};

}

const char** GetEmitFromNames()
{
    return emitFromNames;
}

float RandomShellRadius(float thickness)
{
    const float inner = Urho3D::Clamp(1.0f - thickness, 0.0f, 1.0f);
    return Pow(Urho3D::Lerp(inner * inner * inner, 1.0f, Urho3D::Random()), 1.0f / 3.0f);
}

} // namespace ParticleGraphNodes

} // namespace Urho3D
