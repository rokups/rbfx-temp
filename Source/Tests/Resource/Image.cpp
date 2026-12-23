// Copyright (c) 2021-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"
#include "Urho3D/IO/MemoryBuffer.h"
#include "Urho3D/IO/VectorBuffer.h"
#include "Urho3D/IO/FileSystem.h"
#include "Urho3D/RenderAPI/RenderAPIUtils.h"
#include "Urho3D/Resource/ImageBasis.h"
#include <Urho3D/Core/StringUtils.h>
#include <Urho3D/Graphics/Octree.h>
#include <Urho3D/Graphics/Terrain.h>
#include <Urho3D/Resource/ResourceEvents.h>
#include <Urho3D/Scene/Scene.h>
#include <Urho3D/Resource/Image.h>
#include <Urho3D/Resource/ResourceCache.h>

namespace Tests
{
namespace
{

// These blobs contain texture "SourceAssets/UT_Image.png"
const char* PNG = "iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAAAAXNSR0IArs4c6QAAAARnQU1BAACxjwv8YQUAAAAJcEhZcwAADsMAAA7DAcdvqGQAAABzSURBVDhPY+B0yZZCxqWPb8Qi4/TUq2uRscSt41+R8XAwoMbUWhsZf21jMEfGcSkMb5Dx5E08wch4OBjgqFnqhYyLc/jOI+N9h3y/IGOGdz5yKHgYGDDj7/KtyHhbpoIbMnZr/NuGjO/Xywsg4yFvgLwAAN1K3CAi1LVPAAAAAElFTkSuQmCC";
const char* DXT1 = "RERTIHwAAAAHEAgAEAAAABAAAACAAAAAAAAAAAEAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAVVZFUgAAAABOVlRUAgECACAAAAAEAAAARFhUMQAAAAAAAAAAAAAAAAAAAAAAAAAAABAAAAAAAAAAAAAAAAAAAAAAAAAzCiEKqqqqqh+fES+qqqqqO3s4Q6qqqqrfHsoeqqqqqquxoAmqqqqqIPwg3KqqqqogiyADqqqqqoKdgIWqqqqqU1lFEaqqqqpie2Fjqqqqqg7+AD6qqqqqbgdgB6qqqqr3388Pqqqqqkb7QCOqqqqqH1weJKqqqqoF/OGbqqqqqg==";
const char* DXT3 = "RERTIHwAAAAHEAgAEAAAABAAAAAAAQAAAAAAAAEAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAVVZFUgAAAABOVlRUAgECACAAAAAEAAAARFhUMwAAAAAAAAAAAAAAAAAAAAAAAAAAABAAAAAAAAAAAAAAAAAAAAAAAAAiIiIiIiIiIi0KDQqqqqqqVVVVVVVVVVXbfbp3/////6qqqqqqqqqqGmy6Yv/////u7u7u7u7u7lgf2B2qqqqqMzMzMzMzMzOoead5/////zMzMzMzMzMzIPQg7Kqqqqru7u7u7u7u7gBjIFv/////VVVVVVVVVVWClYGVqqqqqkRERERERERETkFPOaqqqqrMzMzMzMzMzAF0AnP/////7u7u7u7u7u4Jvuq9qqqqqiIiIiIiIiIiaQdJB6qqqqq7u7u7u7u7u/Sf1JeqqqqqREREREREREQitMWy/////4iIiIiIiIiIH0z+Q6qqqqoREREREREREQPc5Nv/////";
const char* DXT5 = "RERTIHwAAAAHEAgAEAAAABAAAAAAAQAAAAAAAAEAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAVVZFUgAAAABOVlRUAgECACAAAAAEAAAARFhUNQAAAAAAAAAAAAAAAAAAAAAAAAAAABAAAAAAAAAAAAAAAAAAAAAAAAAaGgAAAAAAAC0KDQqqqqqqXV0AAAAAAADbfbp3/////62tAAAAAAAAGmy6Yv/////19QAAAAAAAFgf2B2qqqqqKysAAAAAAACoead5/////zc3AAAAAAAAIPQg7Kqqqqrs7AAAAAAAAABjIFv/////U1MAAAAAAACClYGVqqqqqkpKAAAAAAAATkFPOaqqqqrPzwAAAAAAAAF0AnP/////9PQAAAAAAAAJvuq9qqqqqh4eAAAAAAAAaQdJB6qqqqq1tQAAAAAAAPSf1JeqqqqqRkYAAAAAAAAitMWy/////4aGAAAAAAAAH0z+Q6qqqqoQEAAAAAAAAAPc5Nv/////";

SharedPtr<Image> ReadImage(Context* context, const char* data, TextureFormat format)
{
    auto encodedBytes = DecodeBase64(data);
    auto image = MakeShared<Image>(context);
    MemoryBuffer buffer(encodedBytes);
    REQUIRE(image->BeginLoad(buffer));
    REQUIRE(image->GetCompressedFormat() == format);
    auto decompressed = image->GetDecompressedImageLevel(0)->ConvertToRGBA();
    return decompressed;
}

float CompareImages(const Image& lhs, const Image& rhs, bool compareAlpha, float threshold = 0.0f)
{
    REQUIRE(lhs.GetSize() == rhs.GetSize());
    double errorSum = 0.0;
    const IntVector2 size = lhs.GetSize().ToIntVector2();
    for (const IntVector2 index : IntRect(IntVector2::ZERO, size))
    {
        const Color& lhsColor = lhs.GetPixel(index.x_, index.y_);
        const Color& rhsColor = rhs.GetPixel(index.x_, index.y_);
        const Vector4 delta = lhsColor.ToVector4() - rhsColor.ToVector4();
        const float maxDelta = ea::max({ Abs(delta.x_), Abs(delta.y_), Abs(delta.z_), compareAlpha ? Abs(delta.w_) : 0.0f });
        if (maxDelta >= threshold)
            errorSum += ea::min(1.0f, maxDelta * maxDelta);
    }
    return static_cast<float>(Sqrt(errorSum / (size.x_ * size.y_)));
}

ByteVector ReadFormatsFile(Context* context, const ea::string& name)
{
    auto file = context->GetSubsystem<ResourceCache>()->GetFile("Textures/Formats/" + name);
    REQUIRE(file);
    ByteVector data(file->GetSize());
    REQUIRE(file->Read(data.data(), data.size()) == data.size());
    return data;
}

SharedPtr<Image> LoadImageData(Context* context, const ByteVector& data)
{
    auto image = MakeShared<Image>(context);
    MemoryBuffer buffer(data);
    return image->BeginLoad(buffer) ? image : nullptr;
}

SharedPtr<Image> LoadFormatsImage(Context* context, const ea::string& name)
{
    auto image = LoadImageData(context, ReadFormatsFile(context, name));
    REQUIRE(image);
    return image;
}

/// Make a DDS header. Volume if depth is not zero. Write the pixels to the returned buffer.
VectorBuffer MakeDDS(unsigned width, unsigned height, unsigned depth, unsigned numLevels, unsigned bits, unsigned r,
    unsigned g, unsigned b, unsigned a)
{
    VectorBuffer data;
    data.Resize(128);
    const auto write = [&](unsigned offset, unsigned value)
    {
        data.Seek(offset);
        data.WriteUInt(value);
    };
    data.WriteFileID("DDS ");
    write(4, 124);
    write(8, 0x1007);
    write(12, height);
    write(16, width);
    write(24, depth);
    write(28, numLevels);
    write(76, 32);
    write(80, a ? 0x41 : 0x40);
    write(88, bits);
    write(92, r);
    write(96, g);
    write(100, b);
    write(104, a);
    write(108, 0x1000);
    write(112, depth ? 0x200000 : 0);
    data.Seek(128);
    return data;
}

} // namespace

TEST_CASE("Transcode target format is selected by codec and GPU support")
{
    using Codec = ImageSourceCodec;
    const ea::function<bool(TextureFormat)> all = [](TextureFormat) { return true; };
    const ea::function<bool(TextureFormat)> none = [](TextureFormat) { return false; };
    const ea::function<bool(TextureFormat)> etcOnly = [](TextureFormat format)
    {
        const TextureFormat linear = SetTextureFormatSRGB(format, false);
        return linear == TextureFormat::TEX_FORMAT_ETC2_RGB8_UNORM
            || linear == TextureFormat::TEX_FORMAT_ETC2_RGBA8_UNORM;
    };
    const ea::function<bool(TextureFormat)> noSRGB = [](TextureFormat format) { return !IsTextureFormatSRGB(format); };
    const IntVector2 size{8, 8};

    CHECK(SelectImageTranscodeFormat(Codec::ETC1S, size, all) == TextureFormat::TEX_FORMAT_BC3_UNORM);
    CHECK(SelectImageTranscodeFormat(Codec::ETC1S, size, etcOnly) == TextureFormat::TEX_FORMAT_ETC2_RGBA8_UNORM);
    CHECK(SelectImageTranscodeFormat(Codec::UASTC, size, all) == TextureFormat::TEX_FORMAT_BC7_UNORM);
    CHECK(SelectImageTranscodeFormat(Codec::BC1, size, all) == TextureFormat::TEX_FORMAT_BC1_UNORM);
    CHECK(SelectImageTranscodeFormat(Codec::BC2, size, all) == TextureFormat::TEX_FORMAT_BC7_UNORM);
    CHECK(SelectImageTranscodeFormat(Codec::BC5, size, all) == TextureFormat::TEX_FORMAT_BC5_UNORM);
    CHECK(SelectImageTranscodeFormat(Codec::HDR, size, all) == TextureFormat::TEX_FORMAT_BC6H_UF16);
    CHECK(SelectImageTranscodeFormat(Codec::HDR, size, none) == TextureFormat::TEX_FORMAT_RGBA16_FLOAT);
    CHECK(SelectImageTranscodeFormat(Codec::UASTC, size, none) == TextureFormat::TEX_FORMAT_RGBA8_UNORM);
    CHECK(SelectImageTranscodeFormat(Codec::UASTC, size, noSRGB) == TextureFormat::TEX_FORMAT_RGBA8_UNORM);
    CHECK(SelectImageTranscodeFormat(Codec::BC5, size, noSRGB) == TextureFormat::TEX_FORMAT_BC5_UNORM);
    CHECK(SelectImageTranscodeFormat(Codec::UASTC, {6, 6}, all) == TextureFormat::TEX_FORMAT_RGBA8_UNORM);
    CHECK(SelectImageTranscodeFormat(Codec::HDR, {6, 6}, all) == TextureFormat::TEX_FORMAT_RGBA16_FLOAT);
}

TEST_CASE("KTX2, .basis and DDS images are transcoded")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto reference = LoadFormatsImage(context, "RGBA.dds")->GetDecompressedImage();

    // ETC1S is lossy. An independent decoder gives the same error of 0.28 for DXT1.dds.
    const ea::pair<const char*, float> files[] = {{"UASTC.ktx2", 0.1f}, {"ETC1S.basis", 0.2f}, {"BC7.dds", 0.1f},
        {"DXT1.dds", 0.3f}, {"DXT3.dds", 0.3f}, {"DXT5.dds", 0.3f}};
    for (const auto& [name, threshold] : files)
    {
        INFO(name);
        const auto image = LoadFormatsImage(context, name);
        CHECK(CompareImages(*reference, *image->GetDecompressedImage(), false) < threshold);

        REQUIRE(image->GetNumCompressedLevels() == 7);
        for (unsigned level = 0; level < 7; ++level)
        {
            const auto decompressed = image->GetDecompressedImageLevel(level);
            REQUIRE(decompressed);
            CHECK(decompressed->GetWidth() == ea::max(1, image->GetWidth() >> level));
            CHECK(decompressed->GetHeight() == ea::max(1, image->GetHeight() >> level));
        }
        // Out of range levels give the last level.
        CHECK(image->GetDecompressedImageLevel(100)->GetWidth() == ea::max(1, image->GetWidth() >> 6));
    }
}

TEST_CASE("BC5 image keeps the red and green channels")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto reference = LoadFormatsImage(context, "RGBA.dds")->GetDecompressedImage();
    const auto image = LoadFormatsImage(context, "BC5.dds")->GetDecompressedImage();

    REQUIRE(image->GetSize() == reference->GetSize());
    float maxError = 0.0f;
    for (const IntVector2 index : IntRect(IntVector2::ZERO, image->GetSize().ToIntVector2()))
    {
        const Color color = image->GetPixel(index.x_, index.y_);
        const Color expected = reference->GetPixel(index.x_, index.y_);
        maxError = ea::max({maxError, Abs(color.r_ - expected.r_), Abs(color.g_ - expected.g_)});
        REQUIRE(color.b_ == 0.0f);
        REQUIRE(color.a_ == 1.0f);
    }
    CHECK(maxError < 0.2f);
}

TEST_CASE("Cube KTX2 image gives six faces")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto image = LoadFormatsImage(context, "Cube.ktx2");
    REQUIRE(image->IsCubemap());
    CHECK_FALSE(image->IsArray());

    const Color expected[] = {Color::RED, Color::GREEN, Color::BLUE, Color::YELLOW, Color::CYAN, Color::MAGENTA};
    for (const Color& color : expected)
    {
        REQUIRE(image);
        CHECK(image->GetDecompressedImage()->GetPixel(1, 1).Equals(color, 0.1f));
        image = image->GetNextSibling();
    }
    CHECK_FALSE(image);
}

TEST_CASE("HDR KTX2 image is loaded as half float and clamped on decompression")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto image = LoadFormatsImage(context, "UASTC_HDR.ktx2");
    REQUIRE(image->GetCompressedFormat() == TextureFormat::TEX_FORMAT_RGBA16_FLOAT);

    const auto decompressed = image->GetDecompressedImage();
    REQUIRE(decompressed);
    CHECK(decompressed->GetSize() == image->GetSize());
    CHECK(decompressed->GetComponents() == 4);
    CHECK(decompressed->GetPixel(0, 0).a_ == 1.0f);

    const auto subimage = image->GetSubimage(IntRect(0, 0, 4, 4));
    REQUIRE(subimage);
    const auto decompressedSubimage = subimage->GetDecompressedImage();
    REQUIRE(decompressedSubimage);
    CHECK(decompressedSubimage->GetPixel(1, 2) == decompressed->GetPixel(1, 2));

    REQUIRE(image->FlipVertical());
    CHECK(image->GetDecompressedImage());
}

TEST_CASE("KTX2 array with mips is loaded with the correct layers")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto image = LoadFormatsImage(context, "Array.ktx2");
    REQUIRE(image->IsArray());
    REQUIRE(image->GetNumCompressedLevels() == 5);

    Image* layer = image;
    for (const Color& color : {Color::RED, Color::GREEN, Color::BLUE})
    {
        REQUIRE(layer);
        for (unsigned level = 0; level < 5; ++level)
            CHECK(layer->GetDecompressedImageLevel(level)->GetPixel(0, 0).Equals(color, 0.05f));
        layer = layer->GetNextSibling();
    }
    CHECK_FALSE(layer);

    // The uncompressed size of level 0 in the level index is 1 GB.
    ByteVector data = ReadFormatsFile(context, "Array.ktx2");
    const unsigned long long hugeSize = 1ull << 30;
    memcpy(&data[80 + 16], &hugeSize, sizeof(hugeSize));
    CHECK_FALSE(LoadImageData(context, data));
}

TEST_CASE("Truncated compressed images fail to load")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    for (const char* name : {"UASTC.ktx2", "ETC1S.basis", "BC7.dds"})
    {
        const ByteVector data = ReadFormatsFile(context, name);
        for (const unsigned size : {4u, 16u, 100u, data.size() / 2, data.size() - 1})
        {
            INFO(name << " " << size);
            CHECK_FALSE(LoadImageData(context, ByteVector(data.begin(), data.begin() + size)));
        }
    }
}

TEST_CASE("BasisLZ KTX2 image with too small global data fails to load")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    ByteVector data = ReadFormatsFile(context, "ETC1.ktx2");
    REQUIRE(data[44] == 1); // Supercompression scheme is BasisLZ
    memset(&data[72], 0, 8); // Length of the supercompression global data
    CHECK_FALSE(LoadImageData(context, data));
}

TEST_CASE("A failed reload keeps the old image")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto image = LoadFormatsImage(context, "BC7.dds");
    ByteVector data = ReadFormatsFile(context, "BC7.dds");
    data.resize(data.size() / 2);

    MemoryBuffer buffer(data);
    CHECK_FALSE(image->Load(buffer));
    CHECK(image->GetDecompressedImage());

    const auto cube = LoadFormatsImage(context, "Cube.ktx2");
    ByteVector cubeData = ReadFormatsFile(context, "Cube.ktx2");
    cubeData.pop_back();

    MemoryBuffer cubeBuffer(cubeData);
    CHECK_FALSE(cube->Load(cubeBuffer));
    CHECK(cube->IsCubemap());
    CHECK(cube->GetNextSibling());
}

TEST_CASE("KTX1, PVR and unsupported DDS images fail to load")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    for (const char* header : {"\253KTX 11\273\r\n\032\n", "PVR\3"})
    {
        ByteVector data(128);
        memcpy(data.data(), header, strlen(header));
        CHECK_FALSE(LoadImageData(context, data));
    }

    for (const char* fourCC : {"ETC1", "PTC4"})
    {
        INFO(fourCC);
        ByteVector data = ReadFormatsFile(context, "DXT1.dds");
        memcpy(&data[84], fourCC, 4);
        CHECK_FALSE(LoadImageData(context, data));
    }
}

TEST_CASE("A compressed image works as a terrain heightmap")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto heightMap = MakeShared<Image>(context);
    heightMap->SetSize(65, 65, 1);
    heightMap->ClearInt(0);

    auto scene = MakeShared<Scene>(context);
    scene->CreateComponent<Octree>();
    auto terrain = scene->CreateChild()->CreateComponent<Terrain>();
    REQUIRE(terrain->SetHeightMap(heightMap));

    // Reload to block compressed data of a different size.
    const ByteVector data = ReadFormatsFile(context, "DXT1.dds");
    MemoryBuffer buffer(data);
    REQUIRE(heightMap->Load(buffer));
    REQUIRE(heightMap->IsCompressed());
    heightMap->SendEvent(E_RELOADFINISHED);
    CHECK(terrain->GetNumVertices() != IntVector2::ZERO);

    REQUIRE(terrain->SetHeightMap(nullptr));
    CHECK(terrain->SetHeightMap(heightMap));
}

TEST_CASE("All DDS textures of the engine are loaded")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto cache = context->GetSubsystem<ResourceCache>();
    auto fs = context->GetSubsystem<FileSystem>();
    const ea::string binDir = GetParentPath(GetParentPath(fs->GetProgramFileName()));

    ea::vector<ea::string> files;
    ea::vector<ea::string> coreFiles;
    fs->ScanDir(files, binDir + "Data/Textures/", "*.dds", SCAN_FILES | SCAN_RECURSIVE);
    fs->ScanDir(coreFiles, binDir + "CoreData/Textures/", "*.dds", SCAN_FILES | SCAN_RECURSIVE);
    REQUIRE(!files.empty());
    REQUIRE(!coreFiles.empty());
    files.insert(files.end(), coreFiles.begin(), coreFiles.end());

    for (const ea::string& name : files)
    {
        INFO(name.c_str());
        auto file = cache->GetFile("Textures/" + name);
        REQUIRE(file);
        CHECK(MakeShared<Image>(context)->Load(*file));
    }
}

TEST_CASE("DXT images are decompressed")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto imageReference = ReadImage(context, PNG, TextureFormat::TEX_FORMAT_UNKNOWN);
    const auto imageDXT1 = ReadImage(context, DXT1, TextureFormat::TEX_FORMAT_RGBA8_UNORM);
    const auto imageDXT3 = ReadImage(context, DXT3, TextureFormat::TEX_FORMAT_RGBA8_UNORM);
    const auto imageDXT5 = ReadImage(context, DXT5, TextureFormat::TEX_FORMAT_RGBA8_UNORM);

    // Test that reference image is expected
    REQUIRE(imageReference->GetSize() == IntVector3{ 16, 16, 1 });
    REQUIRE(imageReference->GetPixel(4, 12) == 0x46B66920_argb);

    // Test that other images match reference image
    REQUIRE(CompareImages(*imageReference, *imageDXT1, false) < 0.02f);
    REQUIRE(CompareImages(*imageReference, *imageDXT3, true)  < 0.02f);
    REQUIRE(CompareImages(*imageReference, *imageDXT5, true)  < 0.02f);
}

TEST_CASE("ATI2 images are recognized and decompressed")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    // Make a 4x4 image with one block from the header of another DDS file.
    const unsigned char block[16] = {128, 128, 0, 0, 0, 0, 0, 0, 192, 192, 0, 0, 0, 0, 0, 0};
    const unsigned size[2] = {4, 4};
    const unsigned numLevels = 1;
    ByteVector data = ReadFormatsFile(context, "DXT1.dds");
    data.resize(128);
    memcpy(&data[12], size, sizeof(size));
    memcpy(&data[28], &numLevels, sizeof(numLevels));
    memcpy(&data[84], "ATI2", 4);
    data.insert(data.end(), ea::begin(block), ea::end(block));

    const auto image = LoadImageData(context, data);
    REQUIRE(image);
    const auto decompressed = image->GetDecompressedImage();
    REQUIRE(decompressed);
    const unsigned char* rgba = decompressed->GetData();
    for (unsigned i = 0; i < 16; ++i)
    {
        CHECK(rgba[i * 4] == 128);
        CHECK(rgba[i * 4 + 1] == 192);
        CHECK(rgba[i * 4 + 2] == 0);
        CHECK(rgba[i * 4 + 3] == 255);
    }
}

TEST_CASE("24-bit DDS image is expanded to RGBA8")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    // 2x1 D3DFMT_R8G8B8 image, the bytes are in B, G, R order.
    VectorBuffer data = MakeDDS(2, 1, 0, 1, 24, 0xff0000, 0x00ff00, 0x0000ff, 0);
    const unsigned char pixels[] = {10, 20, 30, 40, 50, 60};
    data.Write(pixels, sizeof(pixels));

    const auto image = LoadImageData(context, data.GetBuffer());
    REQUIRE(image);
    REQUIRE(image->GetCompressedFormat() == TextureFormat::TEX_FORMAT_RGBA8_UNORM);
    const unsigned char expected[] = {30, 20, 10, 255, 60, 50, 40, 255};
    const auto decompressed = image->GetDecompressedImage();
    REQUIRE(decompressed);
    CHECK(memcmp(decompressed->GetData(), expected, sizeof(expected)) == 0);
}

TEST_CASE("Truncated raw float DDS image fails to load")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    // 4x4 D3DFMT_A32B32G32R32F image from the header of another DDS file.
    ByteVector data = ReadFormatsFile(context, "DXT1.dds");
    data.resize(128);
    const unsigned size[2] = {4, 4};
    const unsigned numLevels = 1;
    const unsigned fourCC = 116;
    memcpy(&data[12], size, sizeof(size));
    memcpy(&data[28], &numLevels, sizeof(numLevels));
    memcpy(&data[84], &fourCC, sizeof(fourCC));
    data.resize(128 + 4 * 4 * 16);

    const auto image = LoadImageData(context, data);
    REQUIRE(image);
    CHECK(image->GetCompressedFormat() == TextureFormat::TEX_FORMAT_RGBA32_FLOAT);

    data.pop_back();
    CHECK_FALSE(LoadImageData(context, data));
}

TEST_CASE("DDS FourCC DX10 without the FourCC flag is ignored")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    // 1x1 8-bit luminance image. It has no DX10 header.
    VectorBuffer data = MakeDDS(1, 1, 0, 1, 8, 0xff, 0, 0, 0);
    data.Seek(80);
    data.WriteUInt(0x20000); // DDPF_LUMINANCE
    data.WriteFileID("DX10");
    data.Seek(128);
    data.WriteUByte(2);

    const auto image = LoadImageData(context, data.GetBuffer());
    REQUIRE(image);
    CHECK_FALSE(image->IsSRGB());
}

TEST_CASE("BGRA8 volume DDS image is loaded with all mips")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    // 2x1x2 image, then a 1x1x1 mip.
    VectorBuffer data = MakeDDS(2, 1, 2, 2, 32, 0x00ff0000, 0x0000ff00, 0x000000ff, 0xff000000);
    const unsigned char pixels[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20};
    data.Write(pixels, sizeof(pixels));

    const auto image = LoadImageData(context, data.GetBuffer());
    REQUIRE(image);
    CHECK(image->GetDepth() == 2);
    CHECK_FALSE(image->IsSRGB());
    REQUIRE(image->GetNumCompressedLevels() == 2);

    const unsigned char level0[] = {3, 2, 1, 4, 7, 6, 5, 8, 11, 10, 9, 12, 15, 14, 13, 16};
    const unsigned char level1[] = {19, 18, 17, 20};
    CHECK(memcmp(image->GetDecompressedImageLevel(0)->GetData(), level0, sizeof(level0)) == 0);
    CHECK(image->GetDecompressedImageLevel(1)->GetDepth() == 1);
    CHECK(memcmp(image->GetDecompressedImageLevel(1)->GetData(), level1, sizeof(level1)) == 0);

    data.Resize(data.GetSize() - 1);
    CHECK_FALSE(LoadImageData(context, data.GetBuffer()));
}

TEST_CASE("BC1 volume DDS image with mips is decompressed per slice")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    // 4x4x2 image with mips 2x2x1 and 1x1x1, one block of one color per slice.
    VectorBuffer data = MakeDDS(4, 4, 2, 3, 0, 0, 0, 0, 0);
    data.Seek(80);
    data.WriteUInt(0x4); // DDPF_FOURCC
    data.WriteFileID("DXT1");
    data.Seek(128);
    const unsigned char colors[][2] = {{0x00, 0xf8}, {0xe0, 0x07}, {0x1f, 0x00}, {0xff, 0xff}};
    for (const auto& color : colors)
    {
        const unsigned char block[8] = {color[0], color[1], color[0], color[1], 0, 0, 0, 0};
        data.Write(block, sizeof(block));
    }

    const auto image = LoadImageData(context, data.GetBuffer());
    REQUIRE(image);
    REQUIRE(image->GetNumCompressedLevels() == 3);

    const auto level0 = image->GetDecompressedImageLevel(0);
    REQUIRE(level0->GetDepth() == 2);
    CHECK(level0->GetPixel(3, 3, 0) == Color::RED);
    CHECK(level0->GetPixel(3, 3, 1) == Color::GREEN);
    CHECK(image->GetDecompressedImageLevel(1)->GetPixel(1, 1, 0) == Color::BLUE);
    CHECK(image->GetDecompressedImageLevel(2)->GetPixel(0, 0, 0) == Color::WHITE);
}

TEST_CASE("10:10:10:2 and 16:16 DDS images are loaded without conversion")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const unsigned pixel = 0x89abcdef;

    const ea::pair<VectorBuffer, TextureFormat> files[] = {
        {MakeDDS(1, 1, 0, 1, 32, 0x000003ff, 0x000ffc00, 0x3ff00000, 0xc0000000),
            TextureFormat::TEX_FORMAT_RGB10A2_UNORM},
        {MakeDDS(1, 1, 0, 1, 32, 0x0000ffff, 0xffff0000, 0, 0), TextureFormat::TEX_FORMAT_RG16_UNORM},
    };
    for (auto [data, format] : files)
    {
        data.WriteUInt(pixel);

        const auto image = LoadImageData(context, data.GetBuffer());
        REQUIRE(image);
        CHECK(image->GetCompressedFormat() == format);
        CHECK(memcmp(image->GetData(), &pixel, sizeof(pixel)) == 0);
    }
}

} // namespace Tests
