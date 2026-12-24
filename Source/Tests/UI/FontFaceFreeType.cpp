// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "FontUtils.h"

#include <Urho3D/IO/File.h>
#include <Urho3D/UI/UI.h>

namespace
{

unsigned ReadBE(const ea::vector<unsigned char>& data, unsigned offset, unsigned size)
{
    unsigned value = 0;
    for (unsigned i = 0; i < size; ++i)
        value = (value << 8u) | data[offset + i];
    return value;
}

void WriteBE(ea::vector<unsigned char>& data, unsigned value, unsigned size)
{
    for (unsigned i = size; i > 0; --i)
        data.push_back(static_cast<unsigned char>(value >> (8u * (i - 1))));
}

/// Return a font with a "kern" table that moves each glyph closer to the same glyph.
ea::vector<unsigned char> CreateFontWithKerning(Context* context)
{
    auto file = context->GetSubsystem<ResourceCache>()->GetFile("Fonts/NotoSans-Condensed.ttf");
    ea::vector<unsigned char> data(file->GetSize());
    file->Read(data.data(), data.size());

    unsigned numGlyphs = 0;
    unsigned kernEntry = 0;
    for (unsigned i = 0; i < ReadBE(data, 4, 2); ++i)
    {
        const unsigned entry = 12 + 16 * i;
        const ea::string tag(reinterpret_cast<const char*>(&data[entry]), 4);
        if (tag == "maxp")
            numGlyphs = ReadBE(data, ReadBE(data, entry + 8, 4) + 4, 2);
        // The new table takes the place of the "GPOS" entry
        if (tag == "GPOS")
            kernEntry = entry;
    }
    REQUIRE(numGlyphs > 0);
    REQUIRE(kernEntry > 0);

    ea::vector<unsigned char> table;
    for (unsigned value : {0u, 1u, 0u, 14 + 6 * numGlyphs, 1u, numGlyphs, 0u, 0u, 0u})
        WriteBE(table, value, 2);
    for (unsigned i = 0; i < numGlyphs; ++i)
    {
        WriteBE(table, i, 2);
        WriteBE(table, i, 2);
        WriteBE(table, static_cast<unsigned short>(-500), 2);
    }
    // Odd table size
    table.push_back(0);

    ea::vector<unsigned char> entry{'k', 'e', 'r', 'n'};
    WriteBE(entry, 0, 4);
    WriteBE(entry, data.size(), 4);
    WriteBE(entry, table.size(), 4);
    ea::copy(entry.begin(), entry.end(), data.begin() + kernEntry);
    data.insert(data.end(), table.begin(), table.end());
    return data;
}

} // namespace

TEST_CASE("Font face reads a kerning table of odd size")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    Tests::ScopedGraphics graphics(context);

    const auto data = CreateFontWithKerning(context);
    auto font = Tests::LoadFontData(context, "Fonts/Kerning.ttf", data.data(), data.size());

    FontFace* face = font->GetFace(20.0f);
    REQUIRE(face);
    CHECK(face->GetKerning('A', 'A') < 0.0f);
}

TEST_CASE("Font face has kerning for glyphs that are not in the first atlas")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    Tests::ScopedGraphics graphics(context);

    auto ui = context->GetSubsystem<UI>();
    const int maxTextureSize = ui->GetMaxFontTextureSize();
    ui->SetMaxFontTextureSize(128);

    const auto data = CreateFontWithKerning(context);
    auto font = Tests::LoadFontData(context, "Fonts/Kerning.ttf", data.data(), data.size());

    FontFace* face = font->GetFace(20.0f);
    REQUIRE(face);
    REQUIRE(face->HasMutableGlyphs());
    CHECK(face->GetKerning('z', 'z') < 0.0f);

    ui->SetMaxFontTextureSize(maxTextureSize);
}
