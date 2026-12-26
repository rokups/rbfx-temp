// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once

#include "Urho3D/Graphics/Drawable.h"
#include "Urho3D/Math/Color.h"
#include "Urho3D/Math/Rect.h"

namespace Urho3D
{

class Texture2D;

/// %Component that projects an image onto the lit surfaces inside of a box.
/// It has an effect only in DirectLightingMode::ClusteredForward. Other lighting modes ignore it.
///
/// The box is the unit cube (-0.5 to 0.5) with the world transform of the node.
/// The projection goes along the local Z axis, from -Z to +Z. For an observer that looks along the local Z axis,
/// the local X axis is the right side of the image and the local Y axis is the top of the image.
/// Example: Quaternion(90, 0, 0) projects down to a floor, and the top of the image points to the world Z axis.
///
/// The decal changes the color and the normal of a surface before its lighting. A PBR surface becomes dielectric there.
/// The decal does not change emission and roughness. On a transparent surface, it has the opacity of the surface.
/// Unlit materials, and materials with the pixel shader define NODECALS, show no decals.
/// A view has at most 255 decals. Decals that are far or small drop first.
/// A cluster has at most 32 decals and a view has at most 16 different images. Decals with a high sort order drop first.
class URHO3D_API ProjectedDecal : public Drawable
{
    URHO3D_OBJECT(ProjectedDecal, Drawable);

public:
    explicit ProjectedDecal(Context* context);
    ~ProjectedDecal() override;
    /// Register object factory. Drawable must be registered first.
    static void RegisterObject(Context* context);

    void DrawDebugGeometry(DebugRenderer* debug, bool depthTest) override;

    /// Set the image with straight alpha. The decal is not visible without it.
    /// The renderer reads the image from the resource file, so render targets and manual textures do not work.
    void SetDiffuseTexture(Texture2D* texture) { diffuseTexture_ = texture; }
    Texture2D* GetDiffuseTexture() const { return diffuseTexture_; }
    /// Set the optional normal map. X is in the red channel and Y (up) is in the green channel.
    /// Textures for the PACKEDNORMAL shader define do not work.
    void SetNormalTexture(Texture2D* texture) { normalTexture_ = texture; }
    Texture2D* GetNormalTexture() const { return normalTexture_; }
    /// Set the color multiplier. Alpha is the opacity.
    void SetColor(const Color& color) { color_ = color; }
    const Color& GetColor() const { return color_; }
    /// Set the part of both textures that the decal shows. (0, 0) is the top left corner of a texture.
    void SetUVRect(const Rect& rect) { uvRect_ = rect; }
    const Rect& GetUVRect() const { return uvRect_; }
    void SetNormalStrength(float strength) { normalStrength_ = strength; }
    float GetNormalStrength() const { return normalStrength_; }
    /// Set the order. A decal with a larger value covers a decal with a smaller value.
    void SetSortOrder(int order) { sortOrder_ = order; }
    int GetSortOrder() const { return sortOrder_; }
    /// Set the largest angle between the projection and the surface in degrees, from 1 to 90.
    /// The decal fades out near this angle.
    void SetMaxAngle(float angle) { maxAngle_ = Clamp(angle, 1.0f, 90.0f); }
    float GetMaxAngle() const { return maxAngle_; }

    /// Attributes.
    /// @{
    void SetDiffuseTextureAttr(const ResourceRef& value);
    ResourceRef GetDiffuseTextureAttr() const;
    void SetNormalTextureAttr(const ResourceRef& value);
    ResourceRef GetNormalTextureAttr() const;
    /// @}

protected:
    void OnWorldBoundingBoxUpdate() override;

private:
    SharedPtr<Texture2D> diffuseTexture_;
    SharedPtr<Texture2D> normalTexture_;
    Color color_{Color::WHITE};
    Rect uvRect_{Rect::POSITIVE};
    float normalStrength_{1.0f};
    int sortOrder_{};
    float maxAngle_{85.0f};
};

} // namespace Urho3D
