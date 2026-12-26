// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "Urho3D/Precompiled.h"

#include "Urho3D/Graphics/ProjectedDecal.h"

#include "Urho3D/Core/Context.h"
#include "Urho3D/Graphics/DebugRenderer.h"
#include "Urho3D/Graphics/Texture2D.h"
#include "Urho3D/Resource/ResourceCache.h"
#include "Urho3D/Scene/Node.h"

#include "Urho3D/DebugNew.h"

namespace Urho3D
{

static const BoundingBox unitBox{-0.5f, 0.5f};

ProjectedDecal::ProjectedDecal(Context* context)
    : Drawable(context, DRAWABLE_DECAL)
{
}

ProjectedDecal::~ProjectedDecal() = default;

void ProjectedDecal::RegisterObject(Context* context)
{
    context->AddFactoryReflection<ProjectedDecal>(Category_Geometry);

    URHO3D_ACCESSOR_ATTRIBUTE("Is Enabled", IsEnabled, SetEnabled, bool, true, AM_DEFAULT);
    URHO3D_MIXED_ACCESSOR_ATTRIBUTE("Diffuse Texture", GetDiffuseTextureAttr, SetDiffuseTextureAttr, ResourceRef,
        ResourceRef(Texture2D::GetTypeStatic()), AM_DEFAULT);
    URHO3D_MIXED_ACCESSOR_ATTRIBUTE("Normal Texture", GetNormalTextureAttr, SetNormalTextureAttr, ResourceRef,
        ResourceRef(Texture2D::GetTypeStatic()), AM_DEFAULT);
    URHO3D_ACCESSOR_ATTRIBUTE("Color", GetColor, SetColor, Color, Color::WHITE, AM_DEFAULT);
    URHO3D_ACCESSOR_ATTRIBUTE("UV Rect", GetUVRect, SetUVRect, Rect, Rect::POSITIVE, AM_DEFAULT);
    URHO3D_ACCESSOR_ATTRIBUTE("Normal Strength", GetNormalStrength, SetNormalStrength, float, 1.0f, AM_DEFAULT);
    URHO3D_ACCESSOR_ATTRIBUTE("Sort Order", GetSortOrder, SetSortOrder, int, 0, AM_DEFAULT);
    URHO3D_ACCESSOR_ATTRIBUTE("Max Angle", GetMaxAngle, SetMaxAngle, float, 85.0f, AM_DEFAULT);
    URHO3D_ACCESSOR_ATTRIBUTE("Draw Distance", GetDrawDistance, SetDrawDistance, float, 0.0f, AM_DEFAULT);
    URHO3D_ATTRIBUTE("View Mask", int, viewMask_, DEFAULT_VIEWMASK, AM_DEFAULT);
}

void ProjectedDecal::DrawDebugGeometry(DebugRenderer* debug, bool depthTest)
{
    if (debug && IsEnabledEffective())
    {
        const Matrix3x4& transform = node_->GetWorldTransform();
        debug->AddBoundingBox(unitBox, transform, Color::CYAN, depthTest);
        debug->AddLine(transform * Vector3(0.0f, 0.0f, -0.5f), transform * Vector3(0.0f, 0.0f, 0.5f), Color::BLUE, depthTest);
    }
}

void ProjectedDecal::SetDiffuseTextureAttr(const ResourceRef& value)
{
    diffuseTexture_ = GetSubsystem<ResourceCache>()->GetResource<Texture2D>(value.name_);
}

ResourceRef ProjectedDecal::GetDiffuseTextureAttr() const
{
    return GetResourceRef(diffuseTexture_, Texture2D::GetTypeStatic());
}

void ProjectedDecal::SetNormalTextureAttr(const ResourceRef& value)
{
    normalTexture_ = GetSubsystem<ResourceCache>()->GetResource<Texture2D>(value.name_);
}

ResourceRef ProjectedDecal::GetNormalTextureAttr() const
{
    return GetResourceRef(normalTexture_, Texture2D::GetTypeStatic());
}

void ProjectedDecal::OnWorldBoundingBoxUpdate()
{
    worldBoundingBox_ = unitBox.Transformed(node_->GetWorldTransform());
}

} // namespace Urho3D
