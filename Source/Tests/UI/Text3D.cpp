// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "FontUtils.h"

#include <Urho3D/Scene/Scene.h>
#include <Urho3D/UI/Text3D.h>

TEST_CASE("Text3D builds the text again after a change of an effect parameter")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    Tests::ScopedGraphics graphics(context);

    auto scene = MakeShared<Scene>(context);
    auto text = scene->CreateChild()->CreateComponent<Text3D>();
    text->SetFont(Tests::LoadFont(context, "Fonts/NotoSans-Condensed.ttf"), 20.0f);
    text->SetText("Text");

    text->SetTextEffect(TE_SHADOW);
    const Vector3 shadowSize = text->GetWorldBoundingBox().Size();
    text->SetEffectShadowOffset({100, 100});
    CHECK(text->GetWorldBoundingBox().Size().x_ > shadowSize.x_);

    text->SetTextEffect(TE_STROKE);
    const Vector3 strokeSize = text->GetWorldBoundingBox().Size();
    text->SetEffectStrokeThickness(10);
    CHECK(text->GetWorldBoundingBox().Size().x_ > strokeSize.x_);
}
