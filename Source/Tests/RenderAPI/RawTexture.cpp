// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/RenderAPI/RawTexture.h>

TEST_CASE("RawTexture rounds the sample count down to a power of two")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    RawTextureParams params;
    params.type_ = TextureType::Texture2D;
    params.format_ = TextureFormat::TEX_FORMAT_RGBA8_UNORM;
    params.flags_ = TextureFlag::BindRenderTarget;
    params.size_ = {16, 16, 1};

    const ea::pair<unsigned, unsigned> cases[] = {{0, 1}, {1, 1}, {2, 2}, {3, 2}, {7, 4}, {16, 16}, {100, 16}};
    for (const auto& [requested, expected] : cases)
    {
        params.multiSample_ = requested;
        const RawTexture texture{context, params};
        CHECK(texture.GetParams().multiSample_ == expected);
    }
}
