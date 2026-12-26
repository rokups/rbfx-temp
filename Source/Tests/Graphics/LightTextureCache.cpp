// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Texture2D.h>
#include <Urho3D/Graphics/Texture2DArray.h>
#include <Urho3D/RenderPipeline/LightTextureCache.h>
#include <Urho3D/Resource/Image.h>

namespace
{

/// Return a one component image with a horizontal gradient from 0 to 255.
SharedPtr<Image> CreateGradient(Context* context, int width, int height)
{
    auto image = MakeShared<Image>(context);
    image->SetSize(width, height, 1);
    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
            image->GetData()[y * width + x] = static_cast<unsigned char>(x * 255 / (width - 1));
    }
    return image;
}

} // namespace

TEST_CASE("LightTextureCache converts images to layers", "[LightTextureCache]")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    SECTION("Constant color stays unchanged")
    {
        auto image = MakeShared<Image>(context);
        image->SetSize(16, 8, 4);
        for (int i = 0; i < 16 * 8; ++i)
            image->SetPixelInt(i % 16, i / 16, 0x80c86403u);

        const auto result = LightTextureCache::ConvertImage(image, false);
        REQUIRE(result->GetWidth() == LightTextureCache::LayerSize);
        REQUIRE(result->GetHeight() == LightTextureCache::LayerSize);
        REQUIRE(result->GetComponents() == 4);
        for (const IntVector2 pos : {IntVector2{0, 0}, IntVector2{101, 37}, IntVector2{255, 255}})
            CHECK(result->GetPixelInt(pos.x_, pos.y_) == 0x80c86403u);
    }

    SECTION("Gradient of one component is a gray gradient, also for large images")
    {
        for (const int size : {64, 1024})
        {
            const auto result = LightTextureCache::ConvertImage(CreateGradient(context, size, size), false);
            REQUIRE(result->GetWidth() == LightTextureCache::LayerSize);
            CHECK((result->GetPixelInt(0, 10) & 0xffffff) <= 0x010101);
            CHECK((result->GetPixelInt(255, 10) & 0xffffff) >= 0xfefefe);

            bool isGray = true;
            bool isOrdered = true;
            unsigned previous = 0;
            for (int x = 0; x < LightTextureCache::LayerSize; ++x)
            {
                const unsigned color = result->GetPixelInt(x, 10);
                const unsigned r = color & 0xff;
                isGray &= color == (0xff000000u | (r * 0x010101u));
                isOrdered &= r >= previous;
                previous = r;
            }
            CHECK(isGray);
            CHECK(isOrdered);
        }
    }

    SECTION("Two components are gray")
    {
        auto image = MakeShared<Image>(context);
        image->SetSize(2, 2, 2);
        for (int i = 0; i < 4; ++i)
            image->SetPixelInt(i % 2, i / 2, 0x2040u);

        const auto result = LightTextureCache::ConvertImage(image, false);
        CHECK(result->GetPixelInt(100, 100) == 0xff404040u);
    }

    SECTION("sRGB color is linear in the layer")
    {
        auto image = MakeShared<Image>(context);
        image->SetSize(1, 1, 4);
        image->SetPixelInt(0, 0, 0x80808080u);

        const auto result = LightTextureCache::ConvertImage(image, true);
        // Alpha is linear already
        CHECK(result->GetPixelInt(0, 0) == 0x80373737u);
    }

    SECTION("Color of invisible texels does not show with premultiplied alpha")
    {
        // Opaque white and invisible red
        auto image = MakeShared<Image>(context);
        image->SetSize(2, 1, 4);
        image->SetPixelInt(0, 0, 0xffffffffu);
        image->SetPixelInt(1, 0, 0x000000ffu);

        const auto result = LightTextureCache::ConvertImage(image, false, 64, true);
        REQUIRE(result->GetWidth() == 64);
        bool isWhite = true;
        for (int x = 0; x < 64; ++x)
            isWhite &= result->GetPixelInt(x, 0) == (result->GetPixelInt(x, 0) & 0xff) * 0x01010101u;
        CHECK(isWhite);
        CHECK(result->GetPixelInt(0, 0) == 0xffffffffu);
        CHECK(result->GetPixelInt(63, 0) == 0);
    }
}

TEST_CASE("LightTextureCache has no layers without a render device", "[LightTextureCache]")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto cache = MakeShared<LightTextureCache>(context);
    auto texture = MakeShared<Texture2D>(context);

    CHECK(cache->GetLayer(texture) == -1);
    CHECK(cache->GetLayer(nullptr) == -1);
    CHECK(cache->GetTexture() == nullptr);
}
