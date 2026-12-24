// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "FontUtils.h"

#include <Urho3D/IO/VectorBuffer.h>

namespace
{

const char* fontName = "Fonts/NotoSans-Condensed.ttf";

} // namespace

TEST_CASE("Font memory use does not change after a release of temporary faces")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    Tests::ScopedGraphics graphics(context);

    auto font = Tests::LoadFont(context, fontName);
    const unsigned dataSize = font->GetMemoryUse();
    REQUIRE(font->GetFace(20.0f));
    const unsigned faceSize = font->GetMemoryUse();

    VectorBuffer dest;
    font->SaveXML(dest, 20);
    CHECK(font->GetMemoryUse() == faceSize);

    auto bitmapFont = Tests::LoadFont(context, "Fonts/BlueHighway.sdf");
    const unsigned bitmapDataSize = bitmapFont->GetMemoryUse();
    REQUIRE(bitmapFont->GetFace(20.0f));
    bitmapFont->ReleaseFaces();
    CHECK(bitmapFont->GetMemoryUse() == bitmapDataSize);

    font->ReleaseFaces();
    CHECK(font->GetMemoryUse() == dataSize);
}
