// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "FontUtils.h"

#include <Urho3D/Scene/Scene.h>
#include <Urho3D/UI/Text3D.h>
#include <Urho3D/UI/TextRenderer3D.h>

TEST_CASE("TextRenderer3D uses the default font size")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    Tests::ScopedGraphics graphics(context);

    auto scene = MakeShared<Scene>(context);
    auto renderer = scene->CreateComponent<TextRenderer3D>();
    renderer->SetDefaultFontSize(33.0f);

    TextParams3D params;
    params.font_ = Tests::LoadFont(context, "Fonts/NotoSans-Condensed.ttf");
    params.text_ = "Text";
    renderer->AddText3D(Vector3::ZERO, Quaternion::IDENTITY, Color::WHITE, params);
    scene->Update(0.1f);

    ea::vector<Text3D*> texts;
    scene->FindComponents(texts, ComponentSearchFlag::SelfOrChildrenRecursive);
    REQUIRE(texts.size() == 1);
    CHECK(texts[0]->GetFontSize() == 33.0f);
}
