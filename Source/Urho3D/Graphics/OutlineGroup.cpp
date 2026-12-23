// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "Urho3D/Precompiled.h"

#include "Urho3D/Graphics/OutlineGroup.h"
#include "Urho3D/RenderPipeline/ShaderConsts.h"
#include "Urho3D/Scene/Scene.h"

#include "Urho3D/Core/Context.h"
#include "Urho3D/Graphics/Material.h"

namespace Urho3D
{

OutlineGroup::OutlineGroup(Context* context)
    : BaseClassName(context)
{
}

OutlineGroup::~OutlineGroup()
{
}

void OutlineGroup::RegisterObject(Context* context)
{
    context->AddFactoryReflection<OutlineGroup>(Category_Scene);

    URHO3D_ACCESSOR_ATTRIBUTE("Color", GetColor, SetColor, Color, Color::WHITE, AM_DEFAULT);
    URHO3D_ACCESSOR_ATTRIBUTE("Render Order", GetRenderOrder, SetRenderOrder, unsigned, DEFAULT_RENDER_ORDER, AM_DEFAULT);
    URHO3D_ACCESSOR_ATTRIBUTE("Is Debug", IsDebug, SetDebug, bool, false, AM_DEFAULT);
    URHO3D_ACCESSOR_ATTRIBUTE("Drawables", GetDrawablesAttr, SetDrawablesAttr, VariantVector,
        Variant::emptyVariantVector, AM_DEFAULT | AM_COMPONENTIDVECTOR);
}

void OutlineGroup::ApplyAttributes()
{
    auto scene = GetScene();
    if (drawablesDirty_ && scene)
    {
        drawablesDirty_ = false;
        drawables_.clear();
        for (const Variant& drawableId : drawablesAttr_)
        {
            if (Component* component = scene->GetComponent(drawableId.GetUInt()))
            {
                if (Drawable* drawable = component->Cast<Drawable>())
                    AddDrawable(drawable);
            }
        }
    }
}

void OutlineGroup::SetColor(const Color& color)
{
    if (color_ != color)
    {
        color_ = color;

        for (const auto& [_, cached] : materials_)
            cached.material_->SetShaderParameter(ShaderConsts::Custom_OutlineColor, color_.ToVector4(), true);
    }
}

void OutlineGroup::SetRenderOrder(unsigned renderOrder)
{
    if (renderOrder_ != renderOrder)
    {
        renderOrder_ = renderOrder;

        for (const auto& [_, cached] : materials_)
            cached.material_->SetRenderOrder(renderOrder_);
    }
}

void OutlineGroup::SetDrawablesAttr(const VariantVector& drawables)
{
    drawables_.clear();
    drawablesAttr_ = drawables;
    drawablesDirty_ = !drawablesAttr_.empty();
}

const VariantVector& OutlineGroup::GetDrawablesAttr() const
{
    // SceneResolver reads the IDs before ApplyAttributes finds the drawables
    if (drawablesDirty_)
        return drawablesAttr_;

    drawablesAttr_.clear();
    for (Drawable* drawable : drawables_)
    {
        if (drawable)
            drawablesAttr_.push_back(drawable->GetID());
    }
    return drawablesAttr_;
}

bool OutlineGroup::HasDrawables() const
{
    // The outline pass calls this each frame, so expired drawables do not accumulate
    ea::erase_if(drawables_, [](const WeakPtr<Drawable>& drawable) { return drawable.Expired(); });
    return !drawables_.empty();
}

void OutlineGroup::ClearDrawables()
{
    drawables_.clear();
}

bool OutlineGroup::HasDrawable(Drawable* drawable) const
{
    return drawables_.contains(WeakPtr<Drawable>(drawable));
}

bool OutlineGroup::AddDrawable(Drawable* drawable)
{
    return drawables_.emplace(drawable).second;
}

bool OutlineGroup::RemoveDrawable(Drawable* drawable)
{
    return drawables_.erase(WeakPtr<Drawable>(drawable)) > 0;
}

Material* OutlineGroup::GetOutlineMaterial(Material* referenceMaterial)
{
    unsigned hash = referenceMaterial->GetShaderParameterHash();
    CombineHash(hash, referenceMaterial->GetPipelineStateHash());
    for (const auto& [_, texture] : referenceMaterial->GetTextures())
        CombineHash(hash, MakeHash(texture.value_.Get()));

    auto iter = materials_.find(referenceMaterial);
    if (iter == materials_.end())
    {
        ea::erase_if(materials_, [](const auto& item) { return item.second.reference_.Expired(); });
        iter = materials_.emplace(referenceMaterial, CachedMaterial{}).first;
    }

    CachedMaterial& cached = iter->second;
    if (cached.reference_.Get() != referenceMaterial || cached.referenceHash_ != hash)
    {
        if (!cached.material_)
            cached.material_ = MakeShared<Material>(context_);
        cached.reference_ = referenceMaterial;
        cached.referenceHash_ = hash;

        // The reference material animates the values, and each change is copied again
        cached.material_->CopyFrom(referenceMaterial, false);
        cached.material_->SetShaderParameter(ShaderConsts::Custom_OutlineColor, color_.ToVector4(), true);
        cached.material_->SetRenderOrder(renderOrder_);
    }
    return cached.material_;
}

}
