// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "Urho3D/Precompiled.h"

#include "Urho3D/RenderPipeline/LightClusterGrid.h"

#include <EASTL/algorithm.h>

#include <cmath>

#include "Urho3D/DebugNew.h"

namespace Urho3D
{

LightClusterGrid::LightClusterGrid()
    : indices_(TextureWidth * TextureHeight * 4)
    , decalIndices_(TextureWidth * DecalTextureHeight * 4)
{
}

void LightClusterGrid::Define(
    const Matrix3x4& view, const Matrix4& projection, float nearClip, float farClip, bool orthographic)
{
    const Vector4 row3 = projection.Row(3);
    const Vector4 x = (projection.Row(0) + row3) * (SizeX * 0.5f);
    const Vector4 y = (projection.Row(1) + row3) * (SizeY * 0.5f);

    view_ = view;
    worldToCluster_ = Matrix4(x.x_, x.y_, x.z_, x.w_, //
                          y.x_, y.y_, y.z_, y.w_, //
                          0.0f, 0.0f, 1.0f, 0.0f, //
                          row3.x_, row3.y_, row3.z_, row3.w_)
        * view;

    UpdateBounds(projection, nearClip, farClip, orthographic);
}

void LightClusterGrid::DefineStereo(const Matrix3x4& headTransform, ea::span<const Vector3> corners)
{
    const Matrix3x4 headView = headTransform.Inverse();
    const float eyeDistance = Max((corners[0] - corners[8]).Length(), M_MIN_NEARCLIP);
    float minZ = M_LARGE_VALUE;
    for (const Vector3& corner : corners)
        minZ = Min(minZ, (headView * corner).z_);

    // The virtual camera is behind the eyes, so that all corners are in front of it
    const float pullBack = eyeDistance - Min(minZ, 0.0f);
    Matrix3x4 view = headView;
    view.m23_ += pullBack;

    BoundingBox tangents;
    float nearClip = M_LARGE_VALUE;
    float farClip = 0.0f;
    for (const Vector3& corner : corners)
    {
        const Vector3 p = view * corner;
        tangents.Merge(Vector3(p.x_ / p.z_, p.y_ / p.z_, 0.0f));
        nearClip = Min(nearClip, p.z_);
        farClip = Max(farClip, p.z_);
    }

    // The margin hides the rounding errors
    const Vector3 min = tangents.min_ - tangents.Size() * 0.001f;
    const Vector3 size = tangents.Size() * 1.002f;
    const Matrix4 projection(2.0f / size.x_, 0.0f, -1.0f - 2.0f * min.x_ / size.x_, 0.0f, //
        0.0f, 2.0f / size.y_, -1.0f - 2.0f * min.y_ / size.y_, 0.0f, //
        0.0f, 0.0f, 1.0f, 0.0f, //
        0.0f, 0.0f, 1.0f, 0.0f);
    Define(view, projection, nearClip, farClip, false);
}

void LightClusterGrid::UpdateBounds(const Matrix4& projection, float nearClip, float farClip, bool orthographic)
{
    // The depth row is not used: it can be oblique for a reflection camera.
    const Matrix4& p = projection;
    const ea::array<float, 11> key{
        p.m00_, p.m02_, p.m03_, p.m11_, p.m12_, p.m13_, p.m32_, p.m33_, nearClip, farClip, orthographic ? 1.0f : 0.0f};
    if (!bounds_.empty() && key == boundsKey_)
        return;
    boundsKey_ = key;

    const float zn = orthographic ? nearClip : Max(nearClip, farClip / 4096.0f);
    const float zf = Max(farClip, zn + 0.001f);
    const float scale = orthographic ? SizeZ / (zf - zn) : SizeZ / std::log2(zf / zn);
    const float bias = -(orthographic ? zn : std::log2(zn)) * scale;
    depthParams_ = Vector4(scale, bias, orthographic ? 1.0f : 0.0f, 0.0f);

    for (unsigned i = 1; i < SizeZ; ++i)
    {
        const float factor = static_cast<float>(i) / SizeZ;
        boundaries_[i] = orthographic ? Lerp(zn, zf, factor) : zn * std::pow(zf / zn, factor);
    }
    boundaries_[0] = nearClip;
    // The last slice also covers the points behind the far clip distance that the shader clamps to it.
    boundaries_[SizeZ] = zf + (zf - zn);

    bounds_.resize(NumClusters);
    unsigned index = 0;
    for (unsigned z = 0; z < SizeZ; ++z)
    {
        for (unsigned y = 0; y < SizeY; ++y)
        {
            for (unsigned x = 0; x < SizeX; ++x)
            {
                BoundingBox& box = bounds_[index++];
                box.Clear();
                for (unsigned corner = 0; corner < 8; ++corner)
                {
                    const float depth = boundaries_[z + (corner >> 2)];
                    const float ndcX = (x + (corner & 1)) * (2.0f / SizeX) - 1.0f;
                    const float ndcY = (y + ((corner >> 1) & 1)) * (2.0f / SizeY) - 1.0f;
                    const float w = p.m32_ * depth + p.m33_;
                    box.Merge(Vector3((ndcX * w - p.m02_ * depth - p.m03_) / p.m00_,
                        (ndcY * w - p.m12_ * depth - p.m13_) / p.m11_, depth));
                }
            }
        }
    }
}

int LightClusterGrid::GetSlice(float depth) const
{
    const float t = depthParams_.z_ != 0.0f ? depth : std::log2(Max(depth, 1e-6f));
    // Clamp before the conversion: the depth of a very large light does not fit in int
    return FloorToInt(Clamp(t * depthParams_.x_ + depthParams_.y_, 0.0f, SizeZ - 1.0f));
}

IntVector3 LightClusterGrid::GetCluster(const Vector3& worldPos) const
{
    const Vector4 p = worldToCluster_ * Vector4(worldPos, 1.0f);
    return {Clamp(FloorToInt(p.x_ / p.w_), 0, static_cast<int>(SizeX) - 1),
        Clamp(FloorToInt(p.y_ / p.w_), 0, static_cast<int>(SizeY) - 1), GetSlice(p.z_)};
}

/// Return the squared distance from the value to the interval.
static float DistanceSquared(float value, float min, float max)
{
    const float distance = Max(min, Min(value, max)) - value;
    return distance * distance;
}

void LightClusterGrid::Assign(ea::span<const ClusteredLight> lights)
{
    // shortcut: single thread, use WorkQueue if this shows in a profile
    ea::fill(indices_.begin(), indices_.end(), 0);
    ea::array<unsigned char, NumClusters> counts{};

    const unsigned numLights = Min<unsigned>(lights.size(), MaxLights);
    numDropped_ = lights.size() - numLights;

    const Matrix3 viewRotation = view_.ToMatrix3();
    for (unsigned lightIndex = 0; lightIndex < numLights; ++lightIndex)
    {
        const ClusteredLight& light = lights[lightIndex];
        const Vector3 center = view_ * light.position_;
        const Vector3 axis = viewRotation * light.axis_;
        // The margin hides the rounding errors.
        const float range = light.range_ * 1.001f;
        if (center.z_ + range < boundaries_[0] || center.z_ - range > boundaries_[SizeZ])
            continue;

        const bool isCone = light.cosCutoff_ > 0.0f;
        const float sinCutoff = isCone ? Sqrt(Max(0.0f, 1.0f - light.cosCutoff_ * light.cosCutoff_)) : 0.0f;

        const unsigned lastSlice = GetSlice(center.z_ + range);
        for (unsigned z = GetSlice(center.z_ - range); z <= lastSlice; ++z)
        {
            // In one slice, the X bounds depend only on the column and the Y bounds only on the row
            const BoundingBox* sliceBounds = &bounds_[z * SizeY * SizeX];
            const float distanceZ = DistanceSquared(center.z_, sliceBounds->min_.z_, sliceBounds->max_.z_);
            ea::array<float, SizeX> distanceX;
            for (unsigned x = 0; x < SizeX; ++x)
                distanceX[x] = DistanceSquared(center.x_, sliceBounds[x].min_.x_, sliceBounds[x].max_.x_);

            for (unsigned y = 0; y < SizeY; ++y)
            {
                const BoundingBox& rowBox = sliceBounds[y * SizeX];
                const float distanceYZ = distanceZ + DistanceSquared(center.y_, rowBox.min_.y_, rowBox.max_.y_);
                if (distanceYZ > range * range)
                    continue;

                for (unsigned x = 0; x < SizeX; ++x)
                {
                    if (distanceX[x] + distanceYZ > range * range)
                        continue;

                    const unsigned cluster = (z * SizeY + y) * SizeX + x;
                    const BoundingBox& box = bounds_[cluster];
                    if (isCone)
                    {
                        const float radius = box.HalfSize().Length();
                        const Vector3 v = box.Center() - center;
                        const float d = v.DotProduct(axis);
                        const float side = Sqrt(Max(0.0f, v.LengthSquared() - d * d));
                        if (light.cosCutoff_ * side - d * sinCutoff > radius || d > range + radius || d < -radius)
                            continue;
                    }

                    if (counts[cluster] == MaxLightsPerCluster)
                    {
                        ++numDropped_;
                        continue;
                    }
                    indices_[cluster * MaxLightsPerCluster + counts[cluster]++] = lightIndex + 1;
                }
            }
        }
    }
}

void LightClusterGrid::AssignDecals(ea::span<const Matrix3x4> decals)
{
    ea::fill(decalIndices_.begin(), decalIndices_.end(), 0);
    ea::array<unsigned char, NumClusters> counts{};

    const unsigned numDecals = Min<unsigned>(decals.size(), MaxDecals);
    numDroppedDecals_ = decals.size() - numDecals;

    // The margin hides the rounding errors
    const BoundingBox unitBox(-0.5005f, 0.5005f);
    for (unsigned decalIndex = 0; decalIndex < numDecals; ++decalIndex)
    {
        const Matrix3x4 localToView = view_ * decals[decalIndex];
        const Matrix3x4 viewToLocal = localToView.Inverse();
        const BoundingBox viewBox = unitBox.Transformed(localToView);
        if (viewBox.max_.z_ < boundaries_[0] || viewBox.min_.z_ > boundaries_[SizeZ])
            continue;

        const unsigned lastCluster = (GetSlice(viewBox.max_.z_) + 1) * SizeY * SizeX;
        for (unsigned cluster = GetSlice(viewBox.min_.z_) * SizeY * SizeX; cluster < lastCluster; ++cluster)
        {
            // Test the axes of the view space, then the axes of the decal
            const BoundingBox& box = bounds_[cluster];
            if (viewBox.IsInsideFast(box) == OUTSIDE || unitBox.IsInsideFast(box.Transformed(viewToLocal)) == OUTSIDE)
                continue;

            if (counts[cluster] == MaxDecalsPerCluster)
            {
                ++numDroppedDecals_;
                continue;
            }
            decalIndices_[cluster * MaxDecalsPerCluster + counts[cluster]++] = decalIndex + 1;
        }
    }
}

} // namespace Urho3D
