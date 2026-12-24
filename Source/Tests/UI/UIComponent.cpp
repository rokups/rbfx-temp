// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Scene/Scene.h>
#include <Urho3D/UI/UIComponent.h>

TEST_CASE("UIComponent works without graphics")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);

    auto component = scene->CreateChild()->CreateComponent<UIComponent>();
    component->SetViewportIndex(1);
    component->GetRoot()->SetSize(256, 256);

    CHECK(component->GetTexture());
}
