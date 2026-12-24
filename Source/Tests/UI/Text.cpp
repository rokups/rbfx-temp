// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "FontUtils.h"

#include <Urho3D/UI/Text.h>
#include <Urho3D/UI/UI.h>

TEST_CASE("Text width agrees with the character positions of a subpixel font")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    Tests::ScopedGraphics graphics(context);

    // Subpixel positions need light hinting
    auto ui = context->GetSubsystem<UI>();
    const FontHintLevel hintLevel = ui->GetFontHintLevel();
    ui->SetFontHintLevel(FONT_HINT_LEVEL_LIGHT);

    auto text = MakeShared<Text>(context);
    text->SetFont(Tests::LoadFont(context, "Fonts/NotoSans-Condensed.ttf"), 10.0f);
    text->SetText("The quick brown fox jumps over the lazy dog");

    const float end = text->GetCharPosition(text->GetNumChars()).x_ - text->GetCharPosition(0).x_;
    CHECK(Abs(text->GetRowWidth(0) - end) < 0.01f);
    CHECK(text->GetWidth() == CeilToInt(text->GetRowWidth(0)));

    ui->SetFontHintLevel(hintLevel);
}

TEST_CASE("Text selection with the default length goes to the end of the text")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto text = MakeShared<Text>(context);
    text->SetText("abcdefgh");

    text->SetSelection(5);

    CHECK(text->GetSelectionStart() == 5);
    CHECK(text->GetSelectionLength() == 3);
}

TEST_CASE("Text draws all glyphs after a reload of a face with more than one texture")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    Tests::ScopedGraphics graphics(context);

    auto ui = context->GetSubsystem<UI>();
    const int maxTextureSize = ui->GetMaxFontTextureSize();
    ui->SetMaxFontTextureSize(128);

    auto font = Tests::LoadFont(context, "Fonts/NotoSans-Condensed.ttf");
    auto text = MakeShared<Text>(context);
    text->SetFont(font, 20.0f);
    text->SetText("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789");
    font->ReleaseFaces();

    ea::vector<UIBatch> batches;
    ea::vector<float> vertexData;
    text->GetBatches(batches, vertexData, IntRect::ZERO);
    CHECK(vertexData.size() == text->GetNumChars() * 6 * UI_VERTEX_SIZE);

    ui->SetMaxFontTextureSize(maxTextureSize);
}
