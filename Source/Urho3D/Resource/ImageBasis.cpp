// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "Urho3D/Precompiled.h"

#include "Urho3D/Core/Context.h"
#include "Urho3D/Core/Profiler.h"
#include "Urho3D/IO/Deserializer.h"
#include "Urho3D/IO/Log.h"
#include "Urho3D/RenderAPI/RenderAPIUtils.h"
#include "Urho3D/RenderAPI/RenderDevice.h"
#include "Urho3D/Resource/Image.h"
#include "Urho3D/Resource/ImageBasis.h"

#include <basisu_transcoder.h>

#include <EASTL/fixed_vector.h>

#include <new>

// DebugNew.h is not included because it breaks new (std::nothrow).

namespace Urho3D
{

namespace
{

basist::transcoder_texture_format ToTranscoderFormat(TextureFormat format)
{
    using basist::transcoder_texture_format;
    switch (format)
    {
    case TextureFormat::TEX_FORMAT_BC1_UNORM: return transcoder_texture_format::cTFBC1_RGB;
    case TextureFormat::TEX_FORMAT_BC3_UNORM: return transcoder_texture_format::cTFBC3_RGBA;
    case TextureFormat::TEX_FORMAT_BC4_UNORM: return transcoder_texture_format::cTFBC4_R;
    case TextureFormat::TEX_FORMAT_BC5_UNORM: return transcoder_texture_format::cTFBC5_RG;
    case TextureFormat::TEX_FORMAT_BC6H_UF16: return transcoder_texture_format::cTFBC6H;
    case TextureFormat::TEX_FORMAT_BC7_UNORM: return transcoder_texture_format::cTFBC7_RGBA;
    // ETC1 blocks are valid ETC2 blocks.
    case TextureFormat::TEX_FORMAT_ETC2_RGB8_UNORM: return transcoder_texture_format::cTFETC1_RGB;
    case TextureFormat::TEX_FORMAT_ETC2_RGBA8_UNORM: return transcoder_texture_format::cTFETC2_RGBA;
    case TextureFormat::TEX_FORMAT_RGBA16_FLOAT: return transcoder_texture_format::cTFRGBA_HALF;
    default: return transcoder_texture_format::cTFRGBA32;
    }
}

/// Adapter over the KTX2, .basis and DDS transcoders. Use one object per load. The data must outlive the object.
class TranscodeReader
{
public:
    bool Open(const ByteVector& data)
    {
        static const bool initialized = (basist::basisu_transcoder_init(), true);
        (void)initialized;

        data_ = data.data();
        size_ = data.size();
        if (size_ >= 4 && memcmp(data_, "DDS ", 4) == 0)
            return OpenDds();
        if (size_ >= 2 && memcmp(data_, "sB", 2) == 0)
            return OpenBasis();
        return OpenKtx2();
    }

    bool IsSupported(TextureFormat format) const
    {
        const auto target = ToTranscoderFormat(format);
        if (container_ == Container::Dds)
            return dds_.is_transcode_format_supported(target);
        return basist::basis_is_format_supported(target, codec_);
    }

    /// Transcode one mip level. The destination size must be equal to the size of the level in the given format.
    bool Transcode(unsigned level, unsigned layer, unsigned face, unsigned char* dest, unsigned destSize,
        TextureFormat format)
    {
        const auto target = ToTranscoderFormat(format);
        const unsigned width = ea::max(1u, width_ >> level);
        const unsigned height = ea::max(1u, height_ >> level);
        const unsigned unitSize = basist::basis_get_bytes_per_block_or_pixel(target);
        const unsigned numUnits = basist::basis_transcoder_format_is_uncompressed(target)
            ? width * height
            : ((width + 3) / 4) * ((height + 3) / 4);
        const unsigned depth = ea::max(1u, depth_ >> level);
        if (static_cast<unsigned long long>(numUnits) * unitSize * depth != destSize)
            return false;
        if (isVolume_)
            return TranscodeVolumeLevel(level, dest, numUnits, destSize / depth, target);

        basist::ktx2_image_level_info info{};
        switch (container_)
        {
        case Container::Dds:
            return dds_.get_image_level_info(info, level, layer, face) && info.m_orig_width == width
                && info.m_orig_height == height
                && dds_.transcode_image_level(level, layer, face, dest, numUnits, target);

        case Container::Ktx2:
            return ktx2_.get_image_level_info(info, level, layer, face) && info.m_orig_width == width
                && info.m_orig_height == height
                && ktx2_.transcode_image_level(level, layer, face, dest, numUnits, target);

        default:
        {
            const unsigned image = layer * faces_ + face;
            basist::basisu_image_level_info basisInfo{};
            return basis_.get_image_level_info(data_, size_, basisInfo, image, level)
                && basisInfo.m_orig_width == width && basisInfo.m_orig_height == height
                && basis_.transcode_image_level(data_, size_, image, level, dest, numUnits, target);
        }
        }
    }

    unsigned width_{};
    unsigned height_{};
    unsigned depth_{1};
    unsigned levels_{};
    unsigned layers_{1};
    unsigned faces_{1};
    bool isSRGB_{};
    basist::basis_tex_format codec_{basist::basis_tex_format::cETC1S};
    /// Invalid if the data is not DDS.
    basist::dds_format ddsFormat_{};

private:
    enum class Container
    {
        Ktx2,
        Basis,
        Dds
    };

    bool OpenKtx2()
    {
        container_ = Container::Ktx2;
        if (!ktx2_.init(data_, size_))
            return Fail("Invalid or unsupported KTX2 data (volumes are not supported)");
        if (ktx2_.is_video())
            return Fail("Video textures are not supported");
        if (ktx2_.get_faces() == 6 && ktx2_.get_layers() > 1)
            return Fail("Cubemap arrays are not supported");
        // start_transcoding() reads the global data header without a length check.
        const auto& header = ktx2_.get_header();
        if (header.m_supercompression_scheme == basist::KTX2_SS_BASISLZ
            && header.m_sgd_byte_length.get_uint64() < sizeof(basist::ktx2_etc1s_global_data_header))
            return Fail("Invalid KTX2 global data size");
        if (!ktx2_.start_transcoding())
            return Fail("Invalid KTX2 data");
        // start_transcoding() can also detect a video.
        if (ktx2_.is_video())
            return Fail("Video textures are not supported");
        if (!HasValidLevelSizes())
            return Fail("Invalid KTX2 level size");

        width_ = ktx2_.get_width();
        height_ = ktx2_.get_height();
        levels_ = ktx2_.get_levels();
        layers_ = ea::max(1u, ktx2_.get_layers());
        faces_ = ktx2_.get_faces();
        isSRGB_ = ktx2_.is_srgb();
        codec_ = ktx2_.get_basis_tex_format();
        return true;
    }

    /// Reject zstd levels that claim more data than the image has, before the transcoder allocates it.
    bool HasValidLevelSizes() const
    {
        if (ktx2_.get_header().m_supercompression_scheme != basist::KTX2_SS_ZSTANDARD)
            return true;

        const unsigned long long blockWidth = ktx2_.get_block_width();
        const unsigned long long blockHeight = ktx2_.get_block_height();
        const unsigned long long numImages = ea::max(1u, ktx2_.get_layers()) * ktx2_.get_faces();
        const auto& levels = ktx2_.get_level_index();
        for (unsigned level = 0; level < levels.size(); ++level)
        {
            const unsigned long long width = ea::max(1u, ktx2_.get_width() >> level);
            const unsigned long long height = ea::max(1u, ktx2_.get_height() >> level);
            // All codecs that use zstd have blocks of 16 bytes.
            const unsigned long long maxSize = (width + blockWidth - 1) / blockWidth
                * ((height + blockHeight - 1) / blockHeight) * 16 * numImages;
            if (levels[level].m_uncompressed_byte_length.get_uint64() > maxSize)
                return false;
        }
        return true;
    }

    bool OpenDds()
    {
        container_ = Container::Dds;
        // The transcoder rejects volumes. Read them as a stack of 2D slices.
        isVolume_ = size_ >= 128 && ((ReadUInt(112) & 0x200000 /*DDSCAPS2_VOLUME*/) != 0 || ReadUInt(24) > 1);
        if (isVolume_ ? !OpenVolume() : !dds_.init(data_, size_))
            return Fail("Invalid or unsupported DDS data");
        if (!dds_.start_transcoding())
            return Fail("Invalid DDS data");
        if (dds_.get_faces() == 6 && (dds_.get_layers() > 1 || isVolume_))
            return Fail("Cubemap arrays and cubemap volumes are not supported");

        width_ = dds_.get_width();
        height_ = dds_.get_height();
        levels_ = isVolume_ ? ea::max(1u, ReadUInt(28)) : dds_.get_levels();
        layers_ = ea::max(1u, dds_.get_layers());
        faces_ = dds_.get_faces();
        isSRGB_ = IsDdsSRGB();
        ddsFormat_ = dds_.get_dds_format();
        if (isVolume_)
        {
            // Check the length of all levels before the caller allocates memory.
            if (levels_ > 32)
                return Fail("Invalid DDS mip count");
            const VolumeLevel last = GetVolumeLevel(levels_ - 1);
            if (last.offset_ + last.sliceSize_ * last.depth_ > size_)
                return Fail("Truncated DDS volume");
        }
        return true;
    }

    unsigned ReadUInt(unsigned offset) const
    {
        unsigned value{};
        memcpy(&value, data_ + offset, sizeof(value));
        return value;
    }

    static void WriteUInt(ByteVector& data, unsigned offset, unsigned value)
    {
        memcpy(data.data() + offset, &value, sizeof(value));
    }

    bool IsDX10() const { return (data_[80] & 0x4 /*DDPF_FOURCC*/) != 0 && memcmp(data_ + 84, "DX10", 4) == 0; }

    /// Make the header of a 2D image with one level from the volume header.
    void MakeSliceHeader()
    {
        const unsigned headerSize = IsDX10() ? 148 : 128;
        slice_.assign(data_, data_ + ea::min(headerSize, size_));
        slice_.resize(headerSize);
        WriteUInt(slice_, 24, 0); // Depth
        WriteUInt(slice_, 28, 1); // Mip count
        WriteUInt(slice_, 112, ReadUInt(112) & ~0x200000u); // DDSCAPS2_VOLUME
        if (IsDX10())
        {
            WriteUInt(slice_, 132, 3); // 2D
            WriteUInt(slice_, 140, 1); // Array size
        }
    }

    bool OpenVolume()
    {
        depth_ = ea::max(1u, ReadUInt(24));
        if (depth_ > MaxImageDimension)
            return false;

        // The first slice and all data behind it give the format.
        MakeSliceHeader();
        const unsigned headerSize = slice_.size();
        if (size_ <= headerSize)
            return false;
        slice_.insert(slice_.end(), data_ + headerSize, data_ + size_);
        return dds_.init(slice_.data(), slice_.size());
    }

    struct VolumeLevel
    {
        unsigned long long offset_{};
        unsigned long long sliceSize_{};
        unsigned width_{};
        unsigned height_{};
        unsigned depth_{};
        unsigned pitch_{};
        bool isPadded_{};
    };

    VolumeLevel GetVolumeLevel(unsigned level) const
    {
        using DdsFormat = basist::dds_format;
        unsigned blockWidth = 1;
        unsigned unitSize = 4;
        switch (ddsFormat_)
        {
        case DdsFormat::cBC1:
        case DdsFormat::cBC4: blockWidth = 4, unitSize = 8; break;
        case DdsFormat::cBC2:
        case DdsFormat::cBC3:
        case DdsFormat::cBC5:
        case DdsFormat::cBC7: blockWidth = 4, unitSize = 16; break;
        case DdsFormat::cR8G8B8:
        case DdsFormat::cB8G8R8: unitSize = 3; break;
        case DdsFormat::cR5G6B5:
        case DdsFormat::cA1R5G5B5:
        case DdsFormat::cX1R5G5B5:
        case DdsFormat::cA4R4G4B4:
        case DdsFormat::cX4R4G4B4:
        case DdsFormat::cR8G8:
        case DdsFormat::cA8L8: unitSize = 2; break;
        case DdsFormat::cR8:
        case DdsFormat::cA8:
        case DdsFormat::cL8: unitSize = 1; break;
        default: break;
        }

        // Legacy files can pad rows to 4 bytes. This is the same rule as in the transcoder.
        const unsigned tightPitch = width_ * unitSize;
        const unsigned alignedPitch = (tightPitch + 3) & ~3u;

        VolumeLevel result;
        result.isPadded_ = blockWidth == 1 && (ReadUInt(8) & 0x8 /*DDSD_PITCH*/) != 0
            && ReadUInt(20) == alignedPitch && alignedPitch != tightPitch;
        result.offset_ = IsDX10() ? 148 : 128;
        for (unsigned i = 0; i <= level; ++i)
        {
            result.offset_ += result.sliceSize_ * result.depth_;
            result.width_ = ea::max(1u, width_ >> i);
            result.height_ = ea::max(1u, height_ >> i);
            result.depth_ = ea::max(1u, depth_ >> i);
            const unsigned rowSize = (result.width_ + blockWidth - 1) / blockWidth * unitSize;
            result.pitch_ = result.isPadded_ ? (rowSize + 3) & ~3u : rowSize;
            result.sliceSize_ = static_cast<unsigned long long>(result.pitch_)
                * ((result.height_ + blockWidth - 1) / blockWidth);
        }
        return result;
    }

    bool TranscodeVolumeLevel(unsigned level, unsigned char* dest, unsigned numUnits, unsigned destSliceSize,
        basist::transcoder_texture_format target)
    {
        const VolumeLevel source = GetVolumeLevel(level);
        MakeSliceHeader();
        WriteUInt(slice_, 12, source.height_);
        WriteUInt(slice_, 16, source.width_);
        if (source.isPadded_)
            WriteUInt(slice_, 20, source.pitch_);
        else
            WriteUInt(slice_, 8, ReadUInt(8) & ~0x8u);

        const unsigned headerSize = slice_.size();
        unsigned long long offset = source.offset_;
        for (unsigned z = 0; z < source.depth_; ++z, offset += source.sliceSize_, dest += destSliceSize)
        {
            slice_.resize(headerSize);
            slice_.insert(slice_.end(), data_ + offset, data_ + offset + source.sliceSize_);
            basist::dds_transcoder transcoder;
            if (!transcoder.init(slice_.data(), slice_.size()) || !transcoder.start_transcoding()
                || !transcoder.transcode_image_level(0, 0, 0, dest, numUnits, target))
                return false;
        }
        return true;
    }

    /// Legacy headers are linear. The transcoder guesses sRGB for them, so read the DX10 format.
    bool IsDdsSRGB() const
    {
        if (!IsDX10())
            return false;

        switch (ReadUInt(128))
        {
        // All _SRGB formats that the transcoder reads.
        case 29:
        case 72:
        case 75:
        case 78:
        case 91:
        case 93:
        case 99: return true;
        default: return false;
        }
    }

    bool OpenBasis()
    {
        container_ = Container::Basis;
        basist::basisu_file_info fileInfo{};
        if (!basis_.validate_header(data_, size_) || !basis_.get_file_info(data_, size_, fileInfo))
            return Fail("Invalid .basis data");
        if (fileInfo.m_tex_type == basist::cBASISTexTypeVideoFrames)
            return Fail("Video textures are not supported");
        if (fileInfo.m_tex_type == basist::cBASISTexTypeVolume)
            return Fail("Volume textures are not supported");

        const unsigned numImages = fileInfo.m_total_images;
        if (fileInfo.m_tex_type == basist::cBASISTexTypeCubemapArray)
        {
            if (numImages != 6)
                return Fail("Cubemap arrays are not supported");
            faces_ = 6;
        }
        else if (fileInfo.m_tex_type == basist::cBASISTexType2DArray)
            layers_ = numImages;
        // Images of the plain 2D type are independent. Only the first one is loaded.

        basist::basisu_image_info imageInfo{};
        if (!basis_.get_image_info(data_, size_, imageInfo, 0) || !basis_.start_transcoding(data_, size_))
            return Fail("Invalid .basis data");

        width_ = imageInfo.m_orig_width;
        height_ = imageInfo.m_orig_height;
        levels_ = imageInfo.m_total_levels;
        isSRGB_ = fileInfo.m_srgb;
        codec_ = fileInfo.m_tex_format;
        return true;
    }

    static bool Fail(const char* message)
    {
        URHO3D_LOGERROR(message);
        return false;
    }

    bool isVolume_{};
    /// DDS data of one volume slice. dds_ reads it for volumes.
    ByteVector slice_;
    Container container_{};
    const unsigned char* data_{};
    unsigned size_{};
    basist::ktx2_transcoder ktx2_;
    basist::basisu_transcoder basis_;
    basist::dds_transcoder dds_;
};

} // namespace

TextureFormat SelectImageTranscodeFormat(ImageSourceCodec codec, const IntVector2& size,
    const ea::function<bool(TextureFormat)>& isSupported)
{
    using Format = TextureFormat;
    ea::fixed_vector<Format, 5> candidates;
    Format fallback = Format::TEX_FORMAT_RGBA8_UNORM;

    switch (codec)
    {
    case ImageSourceCodec::Uncompressed: break;
    case ImageSourceCodec::HDR:
        candidates = {Format::TEX_FORMAT_BC6H_UF16};
        fallback = Format::TEX_FORMAT_RGBA16_FLOAT;
        break;
    case ImageSourceCodec::ETC1S:
        // Always with alpha, so all layers of an array get the same format.
        candidates = {Format::TEX_FORMAT_BC3_UNORM, Format::TEX_FORMAT_ETC2_RGBA8_UNORM};
        break;
    default:
        if (codec == ImageSourceCodec::BC1)
            candidates.push_back(Format::TEX_FORMAT_BC1_UNORM);
        else if (codec == ImageSourceCodec::BC3)
            candidates.push_back(Format::TEX_FORMAT_BC3_UNORM);
        else if (codec == ImageSourceCodec::BC4)
            candidates.push_back(Format::TEX_FORMAT_BC4_UNORM);
        else if (codec == ImageSourceCodec::BC5)
            candidates.push_back(Format::TEX_FORMAT_BC5_UNORM);
        candidates.push_back(Format::TEX_FORMAT_BC7_UNORM);
        candidates.push_back(Format::TEX_FORMAT_BC3_UNORM);
        candidates.push_back(Format::TEX_FORMAT_ETC2_RGBA8_UNORM);
        break;
    }

    // All candidates are block formats.
    if (size.x_ % 4 != 0 || size.y_ % 4 != 0)
        return fallback;

    for (const Format format : candidates)
    {
        // Texture can force sRGB after the image is loaded.
        if (isSupported(format) && isSupported(SetTextureFormatSRGB(format, true)))
            return format;
    }
    return fallback;
}

bool Image::LoadTranscoded(Deserializer& source)
{
    URHO3D_PROFILE("TranscodeImage");

    const auto data = ea::make_shared<ByteVector>();
    data->resize(source.GetSize());
    source.Seek(0);
    if (source.Read(data->data(), data->size()) != data->size())
    {
        URHO3D_LOGERROR("Could not read image {}", source.GetName());
        return false;
    }

    TranscodeReader reader;
    if (!reader.Open(*data))
    {
        URHO3D_LOGERROR("Could not load image {}", source.GetName());
        return false;
    }

    const unsigned width = reader.width_;
    const unsigned height = reader.height_;
    unsigned maxLevels = 1;
    while ((ea::max({width, height, reader.depth_}) >> maxLevels) != 0)
        ++maxLevels;

    if (width == 0 || height == 0 || width > MaxImageDimension || height > MaxImageDimension || reader.levels_ == 0
        || reader.levels_ > maxLevels || reader.layers_ == 0 || reader.layers_ > MaxImages
        || (reader.faces_ != 1 && reader.faces_ != 6) || reader.layers_ * reader.faces_ > MaxImages)
    {
        URHO3D_LOGERROR("Image {} has an invalid or unsupported size", source.GetName());
        return false;
    }

    ImageSourceCodec codec{};
    const bool isSRGB = reader.isSRGB_;
    using DdsFormat = basist::dds_format;
    if (reader.ddsFormat_ != DdsFormat::cInvalid)
    {
        switch (reader.ddsFormat_)
        {
        case DdsFormat::cBC1: codec = ImageSourceCodec::BC1; break;
        case DdsFormat::cBC2: codec = ImageSourceCodec::BC2; break;
        case DdsFormat::cBC3: codec = ImageSourceCodec::BC3; break;
        case DdsFormat::cBC4: codec = ImageSourceCodec::BC4; break;
        case DdsFormat::cBC5: codec = ImageSourceCodec::BC5; break;
        case DdsFormat::cBC7: codec = ImageSourceCodec::BC7; break;
        default: codec = ImageSourceCodec::Uncompressed; break;
        }
    }
    else if (basist::basis_tex_format_is_hdr(reader.codec_))
        codec = ImageSourceCodec::HDR;
    else if (reader.codec_ == basist::basis_tex_format::cETC1S)
        codec = ImageSourceCodec::ETC1S;
    else
        codec = ImageSourceCodec::UASTC;

    const auto renderDevice = context_->GetSubsystem<RenderDevice>();
    const TextureFormat format = SelectImageTranscodeFormat(
        codec, {static_cast<int>(width), static_cast<int>(height)}, [&](TextureFormat candidate)
    {
        return renderDevice && renderDevice->IsTranscodeTargetSupported(candidate)
            && reader.IsSupported(SetTextureFormatSRGB(candidate, false));
    });

    const IntVector3 sliceSize{static_cast<int>(width), static_cast<int>(height), 1};
    // Multiply by the depth in 64 bits, GetMipLevelSizeInBytes() can overflow for volumes.
    const auto getLevelSize = [&](unsigned level)
    {
        return static_cast<unsigned long long>(GetMipLevelSizeInBytes(format, sliceSize, level))
            * ea::max(1u, reader.depth_ >> level);
    };
    unsigned long long dataSize = 0;
    for (unsigned level = 0; level < reader.levels_; ++level)
        dataSize += getLevelSize(level);

    const unsigned numImages = reader.layers_ * reader.faces_;
    if (dataSize * numImages > MaxImageBytes)
    {
        URHO3D_LOGERROR("Image {} is too large", source.GetName());
        return false;
    }

    // Build all images first, so a failure does not leave this image half loaded.
    // Levels are the outer loop: the transcoder decompresses each zstd level one time.
    ea::vector<ea::shared_array<unsigned char>> images(numImages);
    unsigned offset = 0;
    for (unsigned level = 0; level < reader.levels_; ++level)
    {
        const unsigned levelSize = static_cast<unsigned>(getLevelSize(level));
        for (unsigned index = 0; index < numImages; ++index)
        {
            if (level == 0)
            {
                images[index].reset(new (std::nothrow) unsigned char[dataSize]);
                if (!images[index])
                {
                    URHO3D_LOGERROR("Not enough memory for image {}", source.GetName());
                    return false;
                }
            }

            if (!reader.Transcode(level, index / reader.faces_, index % reader.faces_, images[index].get() + offset,
                    levelSize, format))
            {
                URHO3D_LOGERROR("Could not transcode image {}", source.GetName());
                return false;
            }
        }
        offset += levelSize;
    }

    nextSibling_.Reset();
    Image* currentImage = this;
    for (unsigned index = 0; index < numImages; ++index)
    {
        if (index != 0)
        {
            auto nextImage = MakeShared<Image>(context_);
            nextImage->SetMipMapParams(GetMipMapParams());
            currentImage->nextSibling_ = nextImage;
            currentImage = nextImage;
        }

        currentImage->width_ = width;
        currentImage->height_ = height;
        currentImage->depth_ = reader.depth_;
        currentImage->components_ = GetTextureFormatInfo(format).NumComponents;
        currentImage->compressedFormat_ = format;
        currentImage->numCompressedLevels_ = reader.levels_;
        currentImage->cubemap_ = reader.faces_ == 6;
        currentImage->array_ = reader.layers_ > 1;
        currentImage->sRGB_ = isSRGB;
        currentImage->data_ = images[index];
        currentImage->nextLevel_.Reset();
        currentImage->sourceData_ = data;
        currentImage->sourceLayer_ = index / reader.faces_;
        currentImage->sourceFace_ = index % reader.faces_;
        // Memory use is the size of this image only, GetCompressedLevel() needs it.
        currentImage->SetMemoryUse(static_cast<unsigned>(dataSize));
    }

    return true;
}

bool Image::DecompressSourceLevel(unsigned level, unsigned char* dest) const
{
    TranscodeReader reader;
    if (!reader.Open(*sourceData_))
        return false;

    const IntVector3 levelSize = GetMipLevelSize(GetSize(), level);
    const unsigned numPixels = levelSize.x_ * levelSize.y_ * levelSize.z_;

    if (!basist::basis_tex_format_is_hdr(reader.codec_))
    {
        return reader.Transcode(
            level, sourceLayer_, sourceFace_, dest, numPixels * 4, TextureFormat::TEX_FORMAT_RGBA8_UNORM);
    }

    ea::vector<unsigned char> pixels(numPixels * 8);
    if (!reader.Transcode(level, sourceLayer_, sourceFace_, pixels.data(), pixels.size(),
            TextureFormat::TEX_FORMAT_RGBA16_FLOAT))
        return false;

    CompressedLevel halfLevel;
    halfLevel.data_ = pixels.data();
    halfLevel.format_ = TextureFormat::TEX_FORMAT_RGBA16_FLOAT;
    halfLevel.width_ = levelSize.x_;
    halfLevel.height_ = levelSize.y_;
    halfLevel.depth_ = levelSize.z_;
    return halfLevel.Decompress(dest);
}

} // namespace Urho3D
