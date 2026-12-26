// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once

#include "Urho3D/Container/Ptr.h"
#include "Urho3D/Core/Object.h"

#include <EASTL/vector.h>

namespace Urho3D
{

class Image;
class Texture;
class Texture2DArray;

/// Copies of textures in the layers of one texture array: light ramps and spot light cookies, or images of decals.
class URHO3D_API LightTextureCache : public Object
{
    URHO3D_OBJECT(LightTextureCache, Object);

public:
    static constexpr unsigned NumLayers = 16;
    static constexpr int LayerSize = 256;

    /// The images of the layers are in linear color space if isLinear is true, else they keep the values of the file.
    explicit LightTextureCache(Context* context, int layerSize = LayerSize, bool isLinear = true);
    ~LightTextureCache() override;

    /// Start an update of the lights. A layer stays valid until the end of the next update.
    void BeginUpdate() { ++updateIndex_; }
    /// Return the layer of the texture, or -1 if the texture cannot be in the array.
    int GetLayer(Texture* texture, bool premultiplyAlpha = false);
    /// Return the texture array. Null until the first layer is necessary.
    Texture2DArray* GetTexture() const { return array_; }

    /// Convert an image to the RGBA8 image of one layer. Return null on failure.
    /// If srgb is true, the color changes from gamma to linear space.
    static SharedPtr<Image> ConvertImage(
        const Image* image, bool srgb, int layerSize = LayerSize, bool premultiplyAlpha = false);

private:
    struct Entry
    {
        WeakPtr<Texture> texture_;
        bool premultiplyAlpha_{};
        /// -1 for a texture that cannot be in the array.
        int layer_{};
        unsigned lastUpdate_{};
    };

    /// Return the image of the layer for the texture, or null if the texture cannot be in the array.
    SharedPtr<Image> LoadLayerImage(Texture* texture, bool premultiplyAlpha) const;
    bool CreateTexture();

    const int layerSize_;
    const bool isLinear_;
    ea::vector<Entry> entries_;
    unsigned updateIndex_{};
    SharedPtr<Texture2DArray> array_;
    /// Whether the creation of the texture array failed.
    bool failed_{};
};

} // namespace Urho3D
