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

LightTextureCache::LightTextureCache(Context* context)
    : Object(context)
{
}

LightTextureCache::~LightTextureCache() = default;

int LightTextureCache::GetLayer(Texture* texture)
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
        if (entry.texture_ == texture)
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

    const SharedPtr<Image> image = LoadLayerImage(texture);
    if (image && !array_ && !CreateTexture())
        return -1;

    SubscribeToEvent(texture, E_RELOADFINISHED, [this, texture]
    {
        ea::erase_if(entries_, [texture](const Entry& entry) { return entry.texture_ == texture; });
    });

    if (!image)
    {
        // Remember the failure, so that the file is not decoded again on each frame
        entries_.push_back({WeakPtr<Texture>(texture), -1, updateIndex_});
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

    entries_.push_back({WeakPtr<Texture>(texture), layer, updateIndex_});
    return layer;
}

SharedPtr<Image> LightTextureCache::ConvertImage(const Image* image, bool srgb)
{
    SharedPtr<Image> source;
    if (image->IsCompressed())
    {
        source = image->GetDecompressedImage();
        if (!source)
            return nullptr;
        image = source;
    }

    // Reduce large images first, so that the bilinear filter does not skip texels
    while (image->GetWidth() >= 2 * LayerSize && image->GetHeight() >= 2 * LayerSize)
    {
        source = image->GetNextLevel();
        image = source;
    }

    auto result = MakeShared<Image>(image->GetContext());
    result->SetSize(LayerSize, LayerSize, 4);
    unsigned char* dest = result->GetData();
    for (int y = 0; y < LayerSize; ++y)
    {
        for (int x = 0; x < LayerSize; ++x)
        {
            Color color = image->GetPixelBilinear((x + 0.5f) / LayerSize, (y + 0.5f) / LayerSize);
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

SharedPtr<Image> LightTextureCache::LoadLayerImage(Texture* texture) const
{
    auto cache = GetSubsystem<ResourceCache>();
    const ea::string& name = texture->GetName();
    if (!texture->IsInstanceOf<Texture2D>() || texture->IsRenderTarget() || name.empty() || !cache->Exists(name))
        return nullptr;

    const auto image = cache->GetTempResource<Image>(name);
    return image ? ConvertImage(image, texture->GetSRGB()) : nullptr;
}

bool LightTextureCache::CreateTexture()
{
    auto array = MakeShared<Texture2DArray>(context_);
    array->SetAddressMode(TextureCoordinate::U, ADDRESS_CLAMP);
    array->SetAddressMode(TextureCoordinate::V, ADDRESS_CLAMP);
    array->SetFilterMode(FILTER_TRILINEAR);
    if (!array->SetSize(NumLayers, LayerSize, LayerSize, TextureFormat::TEX_FORMAT_RGBA8_UNORM))
    {
        URHO3D_LOGERROR("Failed to create the light texture array");
        failed_ = true;
        return false;
    }

    array_ = array;
    return true;
}

} // namespace Urho3D
