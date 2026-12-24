// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Texture2D.h>
#include <Urho3D/RmlUI/RmlCanvasComponent.h>
#include <Urho3D/RmlUI/RmlUI.h>
#include <Urho3D/Scene/Scene.h>

TEST_CASE("RmlCanvasComponent takes a texture without graphics")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto scene = MakeShared<Scene>(context);
    auto canvas = scene->CreateChild()->CreateComponent<RmlCanvasComponent>();
    canvas->SetTexture(MakeShared<Texture2D>(context));
    canvas->SetUISize({256, 128});

    CHECK(canvas->GetTexture()->GetSize() == IntVector2(256, 128));
}
