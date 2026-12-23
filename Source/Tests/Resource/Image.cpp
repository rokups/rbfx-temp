// Copyright (c) 2021-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"
#include "Urho3D/IO/MemoryBuffer.h"
#include "Urho3D/Resource/Decompress.h"
#include "Urho3D/Resource/ImageDDS.h"
#include <Urho3D/Core/StringUtils.h>
#include <Urho3D/IO/File.h>
#include <Urho3D/IO/FileSystem.h>
#include <Urho3D/IO/VectorBuffer.h>
#include <Urho3D/Resource/Image.h>
#include <Urho3D/Resource/ImageCube.h>

namespace Tests
{
namespace
{

// These blobs contain texture "SourceAssets/UT_Image.png"
const char* PNG = "iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAAAAXNSR0IArs4c6QAAAARnQU1BAACxjwv8YQUAAAAJcEhZcwAADsMAAA7DAcdvqGQAAABzSURBVDhPY+B0yZZCxqWPb8Qi4/TUq2uRscSt41+R8XAwoMbUWhsZf21jMEfGcSkMb5Dx5E08wch4OBjgqFnqhYyLc/jOI+N9h3y/IGOGdz5yKHgYGDDj7/KtyHhbpoIbMnZr/NuGjO/Xywsg4yFvgLwAAN1K3CAi1LVPAAAAAElFTkSuQmCC";
const char* DXT1 = "RERTIHwAAAAHEAgAEAAAABAAAACAAAAAAAAAAAEAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAVVZFUgAAAABOVlRUAgECACAAAAAEAAAARFhUMQAAAAAAAAAAAAAAAAAAAAAAAAAAABAAAAAAAAAAAAAAAAAAAAAAAAAzCiEKqqqqqh+fES+qqqqqO3s4Q6qqqqrfHsoeqqqqqquxoAmqqqqqIPwg3KqqqqogiyADqqqqqoKdgIWqqqqqU1lFEaqqqqpie2Fjqqqqqg7+AD6qqqqqbgdgB6qqqqr3388Pqqqqqkb7QCOqqqqqH1weJKqqqqoF/OGbqqqqqg==";
const char* DXT3 = "RERTIHwAAAAHEAgAEAAAABAAAAAAAQAAAAAAAAEAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAVVZFUgAAAABOVlRUAgECACAAAAAEAAAARFhUMwAAAAAAAAAAAAAAAAAAAAAAAAAAABAAAAAAAAAAAAAAAAAAAAAAAAAiIiIiIiIiIi0KDQqqqqqqVVVVVVVVVVXbfbp3/////6qqqqqqqqqqGmy6Yv/////u7u7u7u7u7lgf2B2qqqqqMzMzMzMzMzOoead5/////zMzMzMzMzMzIPQg7Kqqqqru7u7u7u7u7gBjIFv/////VVVVVVVVVVWClYGVqqqqqkRERERERERETkFPOaqqqqrMzMzMzMzMzAF0AnP/////7u7u7u7u7u4Jvuq9qqqqqiIiIiIiIiIiaQdJB6qqqqq7u7u7u7u7u/Sf1JeqqqqqREREREREREQitMWy/////4iIiIiIiIiIH0z+Q6qqqqoREREREREREQPc5Nv/////";
const char* DXT5 = "RERTIHwAAAAHEAgAEAAAABAAAAAAAQAAAAAAAAEAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAVVZFUgAAAABOVlRUAgECACAAAAAEAAAARFhUNQAAAAAAAAAAAAAAAAAAAAAAAAAAABAAAAAAAAAAAAAAAAAAAAAAAAAaGgAAAAAAAC0KDQqqqqqqXV0AAAAAAADbfbp3/////62tAAAAAAAAGmy6Yv/////19QAAAAAAAFgf2B2qqqqqKysAAAAAAACoead5/////zc3AAAAAAAAIPQg7Kqqqqrs7AAAAAAAAABjIFv/////U1MAAAAAAACClYGVqqqqqkpKAAAAAAAATkFPOaqqqqrPzwAAAAAAAAF0AnP/////9PQAAAAAAAAJvuq9qqqqqh4eAAAAAAAAaQdJB6qqqqq1tQAAAAAAAPSf1JeqqqqqRkYAAAAAAAAitMWy/////4aGAAAAAAAAH0z+Q6qqqqoQEAAAAAAAAAPc5Nv/////";
const char* ETC1 = "RERTIHwAAAAHEAgAEAAAABAAAACAAAAAAAAAAAEAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAVVZFUgAAAABOVlRUAgECACAAAAAEAAAARVRDMQAAAAAAAAAAAAAAAAAAAAAAAAAAABAAAAAAAAAAAAAAAAAAAAAAAAAIQGgCAAAAAHDg0AL//wAAYGDQAgAAAAAY2MAC//8AAHgwOAIAAAAA8IAAAv//AABYYAACAAAAAJCwEAL//wAAQChwAgAAAABwaBAC//8AALjASAL//wAAAOhIAgAAAACZ/6oA//8AALBoIAL//wAASID4Av//AADYeCACAAAAAA==";
const char* ETC2 = "RERTIHwAAAAHEAgAEAAAABAAAACAAAAAAAAAAAEAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAVVZFUgAAAABOVlRUAgECACAAAAAEAAAARVRDMgAAAAAAAAAAAAAAAAAAAAAAAAAAABAAAAAAAAAAAAAAAAAAAAAAAACERPmGRNBImztj8rvjq7x1MmXytmejLLWNWxSO24jbMT406782e+aPe4YEe4YHkIAuZAQvZALsgEkyBcqwHJZDICj6oirqBR06bAW7bCONg19AFd/CnfgTAWwVgu6YHZOZ/6oA//8AAFpoDFtqRa0IIwH7o4HyMD9ufgxvgEbvyA==";
const char* PVRTC2 = "RERTIHwAAAAHEAgAEAAAABAAAABAAAAAAAAAAAEAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAVVZFUgAAAABOVlRUAgECACAAAAAEAAAAUFRDMgAAAAAAAAAAAAAAAAAAAAAAAAAAABAAAAAAAAAAAAAAAAAAAAAAAADw8PDwKADMKPH08LAFF3Af/////4IjmJIPDw8PwDpgofDw8PAINGB1Dw8PD3Ar+1oPDx8P9QCv7w8PDw9yD39C";
const char* PVRTC4 = "RERTIHwAAAAHEAgAEAAAABAAAACAAAAAAAAAAAEAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAVVZFUgAAAABOVlRUAgECACAAAAAEAAAAUFRDNAAAAAAAAAAAAAAAAAAAAAAAAAAAABAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAJwDaNlBQUFAGFnAf/////3M03Dj/////oaFwHwAAAAAZIudn/////2UV+ltRm5ZqgGnArAAAAABjLc81/////2F3XWUAAAAAYXagHf////+EJLmDAAECAcAq5yAAAAAAj+u8IP////9hC29F/////1Mo8gAAAAAAgw/rdQ==";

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

/// Return RGBA8 DDS image where each byte of the pixel data is its index.
VectorBuffer MakeDDS(int width, int height, int depth, bool isDX10)
{
    DDSurfaceDesc2 ddsd{};
    ddsd.dwSize_ = sizeof(ddsd);
    ddsd.dwWidth_ = width;
    ddsd.dwHeight_ = height;
    ddsd.dwDepth_ = depth;
    ddsd.ddpfPixelFormat_.dwSize_ = sizeof(ddsd.ddpfPixelFormat_);
    if (isDX10)
        ddsd.ddpfPixelFormat_.dwFourCC_ = MakeFourCC('D', 'X', '1', '0');
    else
    {
        ddsd.ddpfPixelFormat_.dwRGBBitCount_ = 32;
        ddsd.ddpfPixelFormat_.dwRBitMask_ = 0x000000ff;
        ddsd.ddpfPixelFormat_.dwGBitMask_ = 0x0000ff00;
        ddsd.ddpfPixelFormat_.dwBBitMask_ = 0x00ff0000;
        ddsd.ddpfPixelFormat_.dwRGBAlphaBitMask_ = 0xff000000;
    }

    VectorBuffer buffer;
    buffer.WriteFileID("DDS ");
    buffer.Write(&ddsd, sizeof(ddsd));
    if (isDX10)
    {
        DDSHeader10 header{};
        header.dxgiFormat = 28; // DXGI_FORMAT_R8G8B8A8_UNORM
        header.arraySize = 1;
        buffer.Write(&header, sizeof(header));
    }
    for (int i = 0; i < width * height * depth * 4; ++i)
        buffer.WriteUByte(static_cast<unsigned char>(i));
    buffer.Seek(0);
    return buffer;
}

} // namespace

TEST_CASE("DX10 RGBA8 DDS image is loaded")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    Image image(context);
    VectorBuffer buffer = MakeDDS(2, 2, 1, true);

    REQUIRE(image.BeginLoad(buffer));
    const auto decompressed = image.GetDecompressedImage();
    REQUIRE(decompressed);
    CHECK(decompressed->GetPixelInt(1, 0) == 0x07060504);
}

TEST_CASE("Volume DDS image is decompressed with all slices")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    Image image(context);
    VectorBuffer buffer = MakeDDS(2, 2, 4, false);

    REQUIRE(image.BeginLoad(buffer));
    const auto decompressed = image.GetDecompressedImage();
    REQUIRE(decompressed);
    REQUIRE(decompressed->GetSize() == IntVector3{2, 2, 4});
    CHECK(decompressed->GetPixelInt(0, 0, 3) == 0x33323130);
}

TEST_CASE("3D image mip level is filled")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    for (const IntVector3 size : {IntVector3{4, 4, 4}, IntVector3{1, 4, 4}, IntVector3{4, 1, 4}})
    {
        Image image(context);
        image.SetSize(size.x_, size.y_, size.z_, 4);
        image.ClearInt(0x64646464);

        const auto mip = image.GetNextLevel();
        REQUIRE(mip);
        for (int i = 0; i < mip->GetWidth() * mip->GetHeight() * mip->GetDepth() * 4; ++i)
            CHECK(mip->GetData()[i] == 0x64);
    }
}

TEST_CASE("Failed image save keeps the target file")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto fileSystem = context->GetSubsystem<FileSystem>();
    const TemporaryDir dir(context, fileSystem->GetTemporaryDir() + "rbfx-image-save");
    const ea::string fileName = dir.GetPath() + "image";

    File(context, fileName, FILE_WRITE).WriteString("content");

    Image image(context);
    image.SetSize(2, 2, 3);
    CHECK_FALSE(image.SaveDDS(fileName));
    Image emptyImage(context);
    CHECK_FALSE(emptyImage.SavePNG(fileName));
    CHECK_FALSE(emptyImage.SaveWEBP(fileName));

    CHECK(File(context, fileName, FILE_READ).ReadString() == "content");
}

TEST_CASE("Direction is projected on the Z faces of the cube")
{
    for (const float z : {1.0f, -1.0f})
    {
        const auto [face, uv] = ImageCube::ProjectDirectionOnFace({0.2f, 0.1f, z});
        CHECK(face == (z > 0 ? FACE_POSITIVE_Z : FACE_NEGATIVE_Z));
        CHECK(uv.Equals({z > 0 ? 0.6f : 0.4f, 0.45f}));
    }
}

TEST_CASE("DXT, ETC and PVRTC images are decompressed")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto imageReference = ReadImage(context, PNG, TextureFormat::TEX_FORMAT_UNKNOWN);
    const auto imageDXT1 = ReadImage(context, DXT1, TextureFormat::TEX_FORMAT_BC1_UNORM);
    const auto imageDXT3 = ReadImage(context, DXT3, TextureFormat::TEX_FORMAT_BC2_UNORM);
    const auto imageDXT5 = ReadImage(context, DXT5, TextureFormat::TEX_FORMAT_BC3_UNORM);
    const auto imageETC1 = ReadImage(context, ETC1, TextureFormat::TEX_FORMAT_ETC2_RGB8_UNORM);
    const auto imageETC2 = ReadImage(context, ETC2, TextureFormat::TEX_FORMAT_ETC2_RGB8_UNORM);
    const auto imagePVRTC2 = ReadImage(context, PVRTC2, EmulatedTextureFormat::TEX_FORMAT_PVRTC_RGBA_2BPP);
    const auto imagePVRTC4 = ReadImage(context, PVRTC4, EmulatedTextureFormat::TEX_FORMAT_PVRTC_RGBA_4BPP);

    // Test that reference image is expected
    REQUIRE(imageReference->GetSize() == IntVector3{ 16, 16, 1 });
    REQUIRE(imageReference->GetPixel(4, 12) == 0x46B66920_argb);

    // Test that other images match reference image
    REQUIRE(CompareImages(*imageReference, *imageDXT1, false) < 0.02f);
    REQUIRE(CompareImages(*imageReference, *imageDXT3, true)  < 0.02f);
    REQUIRE(CompareImages(*imageReference, *imageDXT5, true)  < 0.02f);
    REQUIRE(CompareImages(*imageReference, *imageETC1, false) < 0.02f);
    REQUIRE(CompareImages(*imageReference, *imageETC2, false) < 0.02f);

    REQUIRE(CompareImages(*imageReference, *imagePVRTC2, false) < 0.25f);
    REQUIRE(CompareImages(*imageReference, *imagePVRTC4, false) < 0.15f);
}

TEST_CASE("ATI2 images are recognized and decompressed")
{
    DDPixelFormat pixelFormat{};
    pixelFormat.dwFourCC_ = MakeFourCC('A', 'T', 'I', '2');
    REQUIRE(PickTextureFormat(pixelFormat, 0) == TextureFormat::TEX_FORMAT_BC5_UNORM);

    const unsigned char block[16] = {128, 128, 0, 0, 0, 0, 0, 0, 192, 192, 0, 0, 0, 0, 0, 0};
    unsigned char rgba[4 * 16]{};
    DecompressImageDXT(rgba, block, 4, 4, 1, TextureFormat::TEX_FORMAT_BC5_UNORM);
    for (unsigned i = 0; i < 16; ++i)
    {
        CHECK(rgba[i * 4] == 128);
        CHECK(rgba[i * 4 + 1] == 192);
        CHECK(rgba[i * 4 + 2] == 0);
        CHECK(rgba[i * 4 + 3] == 255);
    }
}

TEST_CASE("Converted DDS image reports its memory use")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    VectorBuffer buffer = MakeDDS(2, 2, 1, false);
    // Swap the red and blue masks, so that the loader converts the pixels
    auto& ddsd = *reinterpret_cast<DDSurfaceDesc2*>(buffer.GetModifiableData() + 4);
    ea::swap(ddsd.ddpfPixelFormat_.dwRBitMask_, ddsd.ddpfPixelFormat_.dwBBitMask_);
    MemoryBuffer source(buffer.GetBuffer());
    Image image(context);
    REQUIRE(image.Load(source));
    CHECK(image.GetMemoryUse() == 2 * 2 * 4);
}

TEST_CASE("sRGB RGBA8 DDS has the DXGI code 29")
{
    DDPixelFormat pixelFormat{};
    pixelFormat.dwFourCC_ = MakeFourCC('D', 'X', '1', '0');
    CHECK(PickTextureFormat(pixelFormat, 29) == TextureFormat::TEX_FORMAT_RGBA8_UNORM_SRGB);
    CHECK(PickTextureFormat(pixelFormat, 26) == TextureFormat::TEX_FORMAT_UNKNOWN);
}

TEST_CASE("Image has no level below the smallest one")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    Image image(context);
    REQUIRE(image.SetSize(2, 2, 4));
    CHECK(image.GetDecompressedImageLevel(1));
    CHECK_FALSE(image.GetDecompressedImageLevel(2));
}

TEST_CASE("Damaged compressed image headers are rejected")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto load = [&](const VectorBuffer& buffer)
    {
        MemoryBuffer source(buffer.GetBuffer());
        Image image(context);
        return image.Load(source);
    };

    VectorBuffer truncated = MakeDDS(4, 4, 1, false);
    truncated.Resize(truncated.GetSize() - 1);
    CHECK_FALSE(load(truncated));

    VectorBuffer huge = MakeDDS(2, 2, 1, false);
    reinterpret_cast<DDSurfaceDesc2*>(huge.GetModifiableData() + 4)->dwWidth_ = 0x40000000;
    CHECK_FALSE(load(huge));

    VectorBuffer header;
    header.WriteFileID("DDS ");
    CHECK_FALSE(load(header));

    // 4x4 BC1 KTX with a level size above the file size
    VectorBuffer ktx;
    ktx.WriteFileID("\253KTX");
    ktx.WriteUInt64(0); // Rest of the identifier
    for (const unsigned value : {0x04030201u, 0u, 1u, 0u, 0x83f1u, 0u, 4u, 4u, 0u, 0u, 1u, 1u, 0u, 100u, 0u, 0u})
        ktx.WriteUInt(value);
    CHECK_FALSE(load(ktx));
}

TEST_CASE("KTX and PVR data must hold all mip levels")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto load = [&](const VectorBuffer& buffer)
    {
        MemoryBuffer source(buffer.GetBuffer());
        Image image(context);
        if (!image.Load(source))
            return false;
        for (unsigned i = 0; i < image.GetNumCompressedLevels(); ++i)
            CHECK(image.GetCompressedLevel(i).data_);
        return true;
    };

    // 8x8 BC1 with a full mip chain
    const unsigned levelSizes[] = {32, 8, 8, 8};
    const unsigned char block[32]{};

    const auto makeKTX = [&](unsigned size)
    {
        VectorBuffer ktx;
        ktx.WriteFileID("\253KTX");
        ktx.WriteUInt64(0); // Rest of the identifier
        for (const unsigned value : {0x04030201u, 0u, 1u, 0u, 0x83f1u, 0u, size, size, 0u, 0u, 1u, 4u, 0u})
            ktx.WriteUInt(value);
        for (const unsigned levelSize : levelSizes)
        {
            ktx.WriteUInt(levelSize);
            ktx.Write(block, levelSize);
        }
        return ktx;
    };
    CHECK(load(makeKTX(8)));
    CHECK_FALSE(load(makeKTX(64)));

    VectorBuffer pvr;
    pvr.WriteFileID("PVR\3");
    for (const unsigned value : {0u, 7u, 0u, 0u, 0u, 8u, 8u, 1u, 1u, 1u, 4u, 0u})
        pvr.WriteUInt(value);
    for (const unsigned levelSize : levelSizes)
        pvr.Write(block, levelSize);
    CHECK(load(pvr));
    pvr.Resize(pvr.GetSize() - 1);
    CHECK_FALSE(load(pvr));
}

TEST_CASE("Image is resampled to one pixel")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    Image image(context);
    REQUIRE(image.SetSize(4, 4, 4));
    image.Clear(Color::RED);

    Image target(context);
    REQUIRE(target.SetSize(2, 2, 4));
    REQUIRE(target.SetSubimage(&image, {0, 0, 1, 1}));
    CHECK(target.GetPixel(0, 0) == Color::RED);

    REQUIRE(image.Resize(1, 1));
    CHECK(image.GetPixel(0, 0) == Color::RED);
}

TEST_CASE("Color LUT of a small image is rejected")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    Image small(context);
    REQUIRE(small.SetSize(16, 16, 3));
    small.Clear(Color::WHITE);
    VectorBuffer png;
    REQUIRE(small.Save(png));

    MemoryBuffer source(png.GetBuffer());
    Image image(context);
    CHECK_FALSE(image.LoadColorLUT(source));
}

TEST_CASE("Direction is projected on the face of the largest axis")
{
    CHECK(ImageCube::ProjectDirectionOnFace({0.8f, 1.0f, 0.0f}).first == FACE_POSITIVE_Y);
    CHECK(ImageCube::ProjectDirectionOnFace({-0.8f, 0.0f, -1.0f}).first == FACE_NEGATIVE_Z);
    CHECK(ImageCube::ProjectDirectionOnFace({-1.0f, 0.8f, 0.8f}).first == FACE_NEGATIVE_X);
}

} // namespace Tests

namespace Tests
{

TEST_CASE("Small mips of DXT images are flipped")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    for (const char format : {'1', '3', '5'})
    {
        // Levels 8x4, 4x2, 2x1 and 1x1
        DDSurfaceDesc2 ddsd{};
        ddsd.dwSize_ = sizeof(ddsd);
        ddsd.dwWidth_ = 8;
        ddsd.dwHeight_ = 4;
        ddsd.dwMipMapCount_ = 4;
        ddsd.ddpfPixelFormat_.dwSize_ = sizeof(ddsd.ddpfPixelFormat_);
        ddsd.ddpfPixelFormat_.dwFourCC_ = MakeFourCC('D', 'X', 'T', format);

        VectorBuffer buffer;
        buffer.WriteFileID("DDS ");
        buffer.Write(&ddsd, sizeof(ddsd));
        const unsigned blockSize = format == '1' ? 8 : 16;
        for (unsigned i = 0; i < 5 * blockSize; ++i)
            buffer.WriteUByte(static_cast<unsigned char>(i * 89 + 31));
        buffer.Seek(0);

        Image image(context);
        REQUIRE(image.Load(buffer));
        for (const bool isVertical : {false, true})
        {
            ea::vector<SharedPtr<Image>> original;
            for (unsigned i = 0; i < 4; ++i)
                original.push_back(image.GetDecompressedImageLevel(i));
            REQUIRE((isVertical ? image.FlipVertical() : image.FlipHorizontal()));
            for (unsigned i = 0; i < 4; ++i)
            {
                const auto flipped = image.GetDecompressedImageLevel(i);
                REQUIRE((isVertical ? original[i]->FlipVertical() : original[i]->FlipHorizontal()));
                CHECK(CompareImages(*flipped, *original[i], true) == 0.0f);
            }
        }
    }
}

} // namespace Tests

namespace Tests
{

TEST_CASE("Compressed subimage holds all pixels of the region")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto bytes = DecodeBase64(DXT1);
    MemoryBuffer buffer(bytes);
    Image image(context);
    REQUIRE(image.Load(buffer));

    const auto small = image.GetSubimage(IntRect(1, 1, 3, 3));
    REQUIRE(small);
    CHECK(small->GetSize() == IntVector3(4, 4, 1));

    const auto unaligned = image.GetSubimage(IntRect(4, 4, 10, 9));
    REQUIRE(unaligned);
    CHECK(unaligned->GetSize() == IntVector3(8, 8, 1));
}

} // namespace Tests

namespace Tests
{

TEST_CASE("Inverted subimage region is rejected")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    Image image(context);
    image.SetSize(8, 8, 4);
    CHECK_FALSE(image.GetSubimage(IntRect(4, 4, 0, 0)));
    CHECK_FALSE(image.SetSubimage(&image, IntRect(4, 4, 0, 0)));
}

} // namespace Tests

namespace Tests
{

TEST_CASE("Image reload drops the state of the previous load")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    DDSurfaceDesc2 ddsd{};
    ddsd.dwSize_ = sizeof(ddsd);
    ddsd.dwWidth_ = 16;
    ddsd.dwHeight_ = 16;
    ddsd.ddsCaps_.dwCaps2_ = 0x0000fc00; // Cube map with all faces
    ddsd.ddpfPixelFormat_.dwSize_ = sizeof(ddsd.ddpfPixelFormat_);
    ddsd.ddpfPixelFormat_.dwFourCC_ = MakeFourCC('D', 'X', 'T', '5');

    VectorBuffer cube;
    cube.WriteFileID("DDS ");
    cube.Write(&ddsd, sizeof(ddsd));
    for (unsigned i = 0; i < 6 * 256; ++i)
        cube.WriteUByte(0);
    cube.Seek(0);

    Image image(context);
    REQUIRE(image.Load(cube));
    REQUIRE(image.IsCubemap());

    // PNG of the same size and component count
    auto bytes = DecodeBase64(PNG);
    MemoryBuffer png(bytes);
    REQUIRE(image.Load(png));
    CHECK_FALSE(image.IsCubemap());
    CHECK_FALSE(image.IsCompressed());
    CHECK_FALSE(image.GetNextSibling());
}

} // namespace Tests

namespace Tests
{

TEST_CASE("Changed image drops the old mip levels")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    Image image(context);
    image.SetSize(2, 2, 4);
    image.Clear(Color::BLACK);
    image.PrecalculateLevels();

    image.SetPixel(0, 0, Color::WHITE);
    CHECK(image.GetNextLevel()->GetPixel(0, 0) != Color::BLACK);

    image.PrecalculateLevels();
    REQUIRE(image.Resize(4, 4));
    CHECK(image.GetNextLevel()->GetWidth() == 2);
}

} // namespace Tests
