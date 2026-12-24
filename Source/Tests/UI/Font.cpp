// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "FontUtils.h"

#include <Urho3D/IO/FileSystem.h>
#include <Urho3D/IO/VectorBuffer.h>
#include <Urho3D/Resource/Image.h>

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

TEST_CASE("Bitmap font keeps fractional metrics and the screen width of glyphs")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    Tests::ScopedGraphics graphics(context);

    const ea::string xml = "<font><common lineHeight=\"12.5\" pages=\"1\"/>"
        "<pages><page id=\"0\" file=\"BlueHighway.png\"/></pages>"
        "<chars count=\"1\"><char id=\"65\" x=\"0\" y=\"0\" width=\"10\" height=\"8\" screenwidth=\"5.5\" "
        "xoffset=\"-0.25\" yoffset=\"1\" xadvance=\"6.5\" page=\"0\"/></chars></font>";
    auto font = Tests::LoadFontData(context, "Fonts/Test.fnt", xml.data(), xml.size());

    FontFace* face = font->GetFace(12.0f);
    REQUIRE(face);
    const FontGlyph* glyph = face->GetGlyph('A');
    REQUIRE(glyph);
    CHECK(face->GetRowHeight() == 12.5f);
    CHECK(glyph->texWidth_ == 10);
    CHECK(glyph->width_ == 5.5f);
    CHECK(glyph->offsetX_ == -0.25f);
    CHECK(glyph->advanceX_ == 6.5f);
}

TEST_CASE("Font save fails if the texture data is not available")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    Tests::ScopedGraphics graphics(context);

    // A headless texture has no data
    auto font = Tests::LoadFont(context, fontName);
    VectorBuffer dest;
    CHECK_FALSE(font->SaveXML(dest, 20));
    CHECK_FALSE(font->SaveXML(dest, 20, true));
}

TEST_CASE("Font does not load a broken face again")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    Tests::ScopedGraphics graphics(context);

    auto fs = context->GetSubsystem<FileSystem>();
    const TemporaryDir dir(context, fs->GetTemporaryDir() + "rbfx-test-broken-font/");
    const ea::string xml = "<font><common pages=\"1\"/><pages><page file=\"Page.png\"/></pages></font>";
    auto font = Tests::LoadFontData(context, dir.GetPath() + "Test.fnt", xml.data(), xml.size());
    CHECK_FALSE(font->GetFace(20.0f));

    // The page image exists now, but the font remembers the failure
    auto image = MakeShared<Image>(context);
    image->SetSize(16, 16, 4);
    REQUIRE(image->SavePNG(dir.GetPath() + "Page.png"));
    CHECK_FALSE(font->GetFace(20.0f));

    font->ReleaseFaces();
    CHECK(font->GetFace(20.0f));
}

TEST_CASE("Font reload resets the glyph offsets")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    Tests::ScopedGraphics graphics(context);

    auto font = Tests::LoadFont(context, fontName);
    font->SetAbsoluteGlyphOffset({3, 4});
    font->SetScaledGlyphOffset({0.5f, 0.5f});
    REQUIRE(context->GetSubsystem<ResourceCache>()->ReloadResource(font));

    CHECK(font->GetTotalGlyphOffset(10.0f) == IntVector2::ZERO);
}
