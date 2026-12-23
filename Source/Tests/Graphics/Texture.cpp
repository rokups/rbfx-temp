// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Texture2D.h>
#include <Urho3D/Resource/XMLFile.h>

TEST_CASE("Texture ignores an unknown address coordinate")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto texture = MakeShared<Texture2D>(context);
    const SamplerStateDesc oldDesc = texture->GetSamplerStateDesc();

    auto file = MakeShared<XMLFile>(context);
    REQUIRE(file->FromString("<texture><address coord=\"x\" mode=\"clamp\"/></texture>"));
    texture->SetParameters(file);

    CHECK(texture->GetSamplerStateDesc() == oldDesc);
}

TEST_CASE("Mipmap generation keeps the default alpha scale")
{
    struct TestTexture : public Texture
    {
        using Texture::CreateMipMapParamsFromXML;
    };

    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto file = MakeShared<XMLFile>(context);
    REQUIRE(file->FromString("<texture><mipmapgen algorithm=\"alphaweighted\"/></texture>"));

    CHECK(TestTexture::CreateMipMapParamsFromXML(file).alphaScaleFactor_ == 1.0f);
}

TEST_CASE("Texture has no size for a level past the last one")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto texture = MakeShared<Texture2D>(context);
    REQUIRE(texture->SetSize(4, 4, TextureFormat::TEX_FORMAT_RGBA8_UNORM));
    REQUIRE(texture->GetLevels() > 0);
    const unsigned lastLevel = texture->GetLevels() - 1;

    CHECK(texture->GetLevelWidth(lastLevel) == 1);
    CHECK(texture->GetLevelWidth(lastLevel + 1) == 0);
    CHECK(texture->GetLevelHeight(lastLevel + 1) == 0);
    CHECK(texture->GetLevelDepth(lastLevel + 1) == 0);
}
