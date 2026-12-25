// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once

#include "Urho3D/Math/BoundingBox.h"
#include "Urho3D/Math/Matrix3x4.h"
#include "Urho3D/Math/Matrix4.h"
#include "Urho3D/Math/Vector4.h"

#include <EASTL/array.h>
#include <EASTL/span.h>
#include <EASTL/vector.h>

namespace Urho3D
{

/// Light volume that LightClusterGrid assigns to clusters.
struct ClusteredLight
{
    /// World space position.
    Vector3 position_;
    float range_{};
    /// World space unit vector that points away from the light.
    Vector3 axis_;
    /// Cosine of the half angle of the cone. Values <= 0 mean a sphere.
    float cosCutoff_{};
};

/// CPU light-to-froxel grid for clustered forward lighting.
class URHO3D_API LightClusterGrid
{
public:
    static constexpr unsigned SizeX = 16;
    static constexpr unsigned SizeY = 8;
    static constexpr unsigned SizeZ = 24;
    /// Number of RGBA32F texels of one light in the light texture.
    static constexpr unsigned LightTexels = 10;
    static constexpr unsigned MaxLights = 255;
    static constexpr unsigned MaxLightsPerCluster = 64;
    /// Size of the index texture in RGBA8 texels.
    static constexpr unsigned TextureWidth = SizeX * MaxLightsPerCluster / 4;
    static constexpr unsigned TextureHeight = SizeY * SizeZ;

    LightClusterGrid();

    /// Set the camera. Call it before Assign.
    void Define(const Matrix3x4& view, const Matrix4& projection, float nearClip, float farClip, bool orthographic);
    /// Set one grid for two eyes. Call it instead of Define.
    /// The head transform has the rotation of an eye and the mid point of the eyes.
    /// The corners are the Frustum::vertices_ of the left eye, then of the right eye.
    void DefineStereo(const Matrix3x4& headTransform, ea::span<const Vector3> corners);
    /// Rebuild the light lists of all clusters. Only the first MaxLights lights are used.
    void Assign(ea::span<const ClusteredLight> lights);

    /// Return the cluster of a world space point. The shader uses the same math.
    IntVector3 GetCluster(const Vector3& worldPos) const;
    const Matrix4& GetWorldToCluster() const { return worldToCluster_; }
    const Vector4& GetDepthParams() const { return depthParams_; }
    /// Return TextureWidth * TextureHeight * 4 bytes. A byte is the light index + 1. Zero ends a list.
    const ea::vector<unsigned char>& GetIndices() const { return indices_; }
    /// Return the number of lights and light references that did not fit in the last Assign.
    unsigned GetNumDropped() const { return numDropped_; }

private:
    static constexpr unsigned NumClusters = SizeX * SizeY * SizeZ;

    void UpdateBounds(const Matrix4& projection, float nearClip, float farClip, bool orthographic);
    int GetSlice(float depth) const;

    Matrix3x4 view_;
    Matrix4 worldToCluster_;
    Vector4 depthParams_;
    /// Inputs of the current cluster bounds.
    ea::array<float, 11> boundsKey_{};
    /// View space depth of the slice boundaries.
    ea::array<float, SizeZ + 1> boundaries_{};
    /// View space bounds of the clusters.
    ea::vector<BoundingBox> bounds_;
    ea::vector<unsigned char> indices_;
    unsigned numDropped_{};
};

} // namespace Urho3D
