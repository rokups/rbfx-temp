// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once

#include "Urho3D/Core/Signal.h"
#include "Urho3D/Graphics/Animation.h"
#include "Urho3D/SystemUI/ResourceInspectorWidget.h"
#include "Urho3D/SystemUI/Widgets.h"

namespace Urho3D
{

/// SystemUI widget used to edit 2D texture.
class URHO3D_API Texture2DInspectorWidget : public ResourceInspectorWidget
{
    URHO3D_OBJECT(Texture2DInspectorWidget, ResourceInspectorWidget);

public:
    Texture2DInspectorWidget(Context* context, const ResourceVector& resources);
    ~Texture2DInspectorWidget() override;

    void RenderContent() override;
    bool CanSave() const override { return false; }

private:
    static const ea::vector<PropertyDesc> properties;
};

/// Render read-only information about the textures. All resources must be textures.
void RenderTextureInfo(const ResourceInspectorWidget::ResourceVector& resources);

} // namespace Urho3D
