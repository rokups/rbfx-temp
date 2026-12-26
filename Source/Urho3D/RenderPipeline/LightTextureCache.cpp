// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "Urho3D/Precompiled.h"

#include "Urho3D/RenderPipeline/LightTextureCache.h"

#include "Urho3D/Graphics/Texture2D.h"
#include "Urho3D/Graphics/Texture2DArray.h"
#include "Urho3D/IO/Log.h"
#include "Urho3D/RenderAPI/RenderDevice.h"
#include "Urho3D/Resource/Image.h"
#include "Urho3D/Resource/ResourceCache.h"
#include "Urho3D/Resource/ResourceEvents.h"

#include <EASTL/algorithm.h>
#include <EASTL/bitset.h>

#include "Urho3D/DebugNew.h"

namespace Urho3D
{

LightTextureCache::LightTextureCache(Context* context, int layerSize, bool isLinear)
    : Object(context)
    , layerSize_(layerSize)
    , isLinear_(isLinear)
{
}

LightTextureCache::~LightTextureCache() = default;

int LightTextureCache::GetLayer(Texture* texture, bool premultiplyAlpha)
{
    if (!texture || failed_ || !GetSubsystem<RenderDevice>())
        return -1;

    if (array_ && array_->IsDataLost())
    {
        entries_.clear();
        array_->ClearDataLost();
    }
    ea::erase_if(entries_, [](const Entry& entry) { return entry.texture_.Expired(); });

    for (Entry& entry : entries_)
    {
        if (entry.texture_ == texture && entry.premultiplyAlpha_ == premultiplyAlpha)
        {
            entry.lastUpdate_ = updateIndex_;
            return entry.layer_;
        }
    }

    // Find a free layer, or else the oldest entry. Keep the entries of the previous update: a light that comes later
    // in this update can need them, and the lights would replace the layers of each other on each frame.
    ea::bitset<NumLayers> usedLayers;
    auto victim = entries_.end();
    for (auto iter = entries_.begin(); iter != entries_.end(); ++iter)
    {
        if (iter->layer_ < 0)
            continue;
        usedLayers.set(iter->layer_);
        if (updateIndex_ - iter->lastUpdate_ > 1
            && (victim == entries_.end() || iter->lastUpdate_ < victim->lastUpdate_))
            victim = iter;
    }

    int layer = 0;
    while (layer < static_cast<int>(NumLayers) && usedLayers.test(layer))
        ++layer;
    const bool isFull = layer == static_cast<int>(NumLayers);
    if (isFull && victim == entries_.end())
        return -1;

    const SharedPtr<Image> image = LoadLayerImage(texture, premultiplyAlpha);
    if (image && !array_ && !CreateTexture())
        return -1;

    SubscribeToEvent(texture, E_RELOADFINISHED, [this, texture]
    {
        ea::erase_if(entries_, [texture](const Entry& entry) { return entry.texture_ == texture; });
    });

    if (!image)
    {
        // Remember the failure, so that the file is not decoded again on each frame
        entries_.push_back({WeakPtr<Texture>(texture), premultiplyAlpha, -1, updateIndex_});
        return -1;
    }

    if (isFull)
    {
        layer = victim->layer_;
        entries_.erase(victim);
    }

    SharedPtr<Image> mip = image;
    for (unsigned level = 0; mip && level < array_->GetLevels(); ++level, mip = mip->GetNextLevel())
        array_->SetData(layer, level, 0, 0, mip->GetWidth(), mip->GetHeight(), mip->GetData());

    entries_.push_back({WeakPtr<Texture>(texture), premultiplyAlpha, layer, updateIndex_});
    return layer;
}

SharedPtr<Image> LightTextureCache::ConvertImage(
    const Image* image, bool srgb, int layerSize, bool premultiplyAlpha)
{
    SharedPtr<Image> source;
    if (image->IsCompressed())
    {
        source = image->GetDecompressedImage();
        if (!source)
            return nullptr;
        image = source;
    }

    const unsigned numComponents = image->GetComponents();
    if (premultiplyAlpha && (numComponents == 2 || numComponents == 4))
    {
        // Do this before the filters, so that the color of invisible texels does not show at the edges
        auto premultiplied = MakeShared<Image>(image->GetContext());
        premultiplied->SetSize(image->GetWidth(), image->GetHeight(), 4);
        const unsigned char* src = image->GetData();
        unsigned char* dest = premultiplied->GetData();
        const int numPixels = image->GetWidth() * image->GetHeight();
        for (int i = 0; i < numPixels; ++i, src += numComponents)
        {
            const unsigned alpha = src[numComponents - 1];
            for (unsigned channel = 0; channel < 3; ++channel)
                *dest++ = static_cast<unsigned char>((src[numComponents == 4 ? channel : 0] * alpha + 127) / 255);
            *dest++ = static_cast<unsigned char>(alpha);
        }
        source = premultiplied;
        image = source;
    }

    // Reduce large images first, so that the bilinear filter does not skip texels
    while (image->GetWidth() >= 2 * layerSize && image->GetHeight() >= 2 * layerSize)
    {
        source = image->GetNextLevel();
        image = source;
    }

    auto result = MakeShared<Image>(image->GetContext());
    result->SetSize(layerSize, layerSize, 4);
    unsigned char* dest = result->GetData();
    for (int y = 0; y < layerSize; ++y)
    {
        for (int x = 0; x < layerSize; ++x)
        {
            Color color = image->GetPixelBilinear((x + 0.5f) / layerSize, (y + 0.5f) / layerSize);
            if (image->GetComponents() <= 2)
                color.g_ = color.b_ = color.r_;
            if (srgb)
                color = color.GammaToLinear();

            // Round here: Color::ToUInt truncates and makes the filtered values darker
            for (float value : {color.r_, color.g_, color.b_, color.a_})
                *dest++ = static_cast<unsigned char>(Clamp(RoundToInt(value * 255.0f), 0, 255));
        }
    }
    return result;
}

SharedPtr<Image> LightTextureCache::LoadLayerImage(Texture* texture, bool premultiplyAlpha) const
{
    auto cache = GetSubsystem<ResourceCache>();
    const ea::string& name = texture->GetName();
    if (!texture->IsInstanceOf<Texture2D>() || texture->IsRenderTarget() || name.empty() || !cache->Exists(name))
        return nullptr;

    const auto image = cache->GetTempResource<Image>(name);
    return image ? ConvertImage(image, isLinear_ && texture->GetSRGB(), layerSize_, premultiplyAlpha) : nullptr;
}

bool LightTextureCache::CreateTexture()
{
    auto array = MakeShared<Texture2DArray>(context_);
    array->SetAddressMode(TextureCoordinate::U, ADDRESS_CLAMP);
    array->SetAddressMode(TextureCoordinate::V, ADDRESS_CLAMP);
    array->SetFilterMode(FILTER_TRILINEAR);
    if (!array->SetSize(NumLayers, layerSize_, layerSize_, TextureFormat::TEX_FORMAT_RGBA8_UNORM))
    {
        URHO3D_LOGERROR("Failed to create the texture array for lights or decals");
        failed_ = true;
        return false;
    }

    array_ = array;
    return true;
}

} // namespace Urho3D
