// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once

#include "Urho3D/Math/Vector2.h"
#include "Urho3D/RenderAPI/RenderAPIDefs.h"

#include <EASTL/functional.h>

namespace Urho3D
{

/// Limits for untrusted image files.
constexpr unsigned MaxImageDimension = 16384;
constexpr unsigned MaxImages = 2048;
constexpr unsigned long long MaxImageBytes = 1ull << 31;

/// Codec of the data in a KTX2, .basis or DDS file.
enum class ImageSourceCodec
{
    ETC1S,
    /// UASTC LDR and all other LDR codecs.
    UASTC,
    HDR,
    BC1,
    BC2,
    BC3,
    BC4,
    BC5,
    BC7,
    /// Uncompressed DDS. It has no block candidates.
    Uncompressed
};

/// Return the GPU format to transcode to. It is the first format that isSupported accepts.
/// RGBA8 (LDR) and RGBA16_FLOAT (HDR) are the fallbacks. The sRGB variant of a format must also be supported.
URHO3D_API TextureFormat SelectImageTranscodeFormat(ImageSourceCodec codec, const IntVector2& size,
    const ea::function<bool(TextureFormat)>& isSupported);

} // namespace Urho3D
