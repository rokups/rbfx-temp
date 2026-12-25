// Copyright (c) 2017-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/RenderAPI/RenderAPIUtils.h>

TEST_CASE("Grayscale texture formats are detected by channel count")
{
    CHECK(IsGrayscaleTextureFormat(TextureFormat::TEX_FORMAT_R8_UNORM));
    CHECK(IsGrayscaleTextureFormat(TextureFormat::TEX_FORMAT_RG8_UNORM));
    CHECK(IsGrayscaleTextureFormat(TextureFormat::TEX_FORMAT_BC4_UNORM));
    CHECK(IsGrayscaleTextureFormat(TextureFormat::TEX_FORMAT_R32_FLOAT));

    CHECK_FALSE(IsGrayscaleTextureFormat(TextureFormat::TEX_FORMAT_UNKNOWN));
    CHECK_FALSE(IsGrayscaleTextureFormat(TextureFormat::TEX_FORMAT_RGBA8_UNORM));
    CHECK_FALSE(IsGrayscaleTextureFormat(TextureFormat::TEX_FORMAT_RGBA8_UNORM_SRGB));
    CHECK_FALSE(IsGrayscaleTextureFormat(TextureFormat::TEX_FORMAT_BC1_UNORM));
    CHECK_FALSE(IsGrayscaleTextureFormat(TextureFormat::TEX_FORMAT_BC7_UNORM));
    // Packed color formats
    CHECK_FALSE(IsGrayscaleTextureFormat(TextureFormat::TEX_FORMAT_RGB10A2_UNORM));
    CHECK_FALSE(IsGrayscaleTextureFormat(TextureFormat::TEX_FORMAT_R11G11B10_FLOAT));
    CHECK_FALSE(IsGrayscaleTextureFormat(TextureFormat::TEX_FORMAT_B5G6R5_UNORM));
}
