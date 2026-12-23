// Copyright (c) 2017-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../Assets/CompressTextureTransformer.h"

#include <Urho3D/IO/File.h>
#include <Urho3D/Resource/Image.h>

#include <EASTL/finally.h>

#include <basisu_comp.h>

namespace Urho3D
{

namespace
{

const StringVector defaultPatterns{R"(.+\.(png|jpg|jpeg|tga|bmp|webp))"};

const char* codecNames[] = {"UASTC", "ETC1S", nullptr};

} // namespace

void Assets_CompressTextureTransformer(Context* context, Project* project)
{
    if (!context->IsReflected<CompressTextureTransformer>())
        CompressTextureTransformer::RegisterObject(context);
}

CompressTextureTransformer::CompressTextureTransformer(Context* context)
    : AssetTransformer(context)
    , fileNamePatterns_(defaultPatterns)
{
}

void CompressTextureTransformer::RegisterObject(Context* context)
{
    context->AddFactoryReflection<CompressTextureTransformer>(Category_Transformer);

    // clang-format off
    URHO3D_ATTRIBUTE_EX("File Name Regex", StringVector, fileNamePatterns_, MarkRegexesDirty, defaultPatterns, AM_DEFAULT);
    URHO3D_ENUM_ATTRIBUTE("Codec", codec_, codecNames, Codec::UASTC, AM_DEFAULT);
    URHO3D_ATTRIBUTE("sRGB", bool, sRGB_, true, AM_DEFAULT);
    // clang-format on
}

bool CompressTextureTransformer::IsApplicable(const AssetTransformerInput& input)
{
    EnsureInitialized();

    const ea::string& resourceName = input.resourceName_;
    for (const std::regex& r : fileNamePatternsRegex_)
    {
        if (std::regex_match(resourceName.begin(), resourceName.end(), r))
            return true;
    }

    return false;
}

bool CompressTextureTransformer::Execute(
    const AssetTransformerInput& input, AssetTransformerOutput& output, const AssetTransformerVector& transformers)
{
    const ea::string outputFileName = input.tempPath_ + ReplaceExtension(input.resourceName_, ".ktx2");

    // The first matching entry wins. Entries of deeper folders run first.
    if (GetSubsystem<FileSystem>()->FileExists(outputFileName))
        return true;

    // shortcut: a sibling that is added later is not detected until the first asset is processed again
    const ea::string sibling = FindSibling(input, outputFileName);
    if (!sibling.empty())
    {
        // Process the asset again if the sibling is removed. Temporary files cannot be dependencies.
        if (input.inputFileName_ == input.originalInputFileName_)
            AddDependency(input, output, sibling);
        return true;
    }

    static const bool initialized = basisu::basisu_encoder_init();
    if (!initialized)
    {
        URHO3D_LOGERROR("Failed to initialize texture encoder");
        return false;
    }

    uint32_t flags = basisu::cFlagKTX2 | basisu::cFlagKTX2UASTCSuperCompression | basisu::cFlagGenMipsWrap
        | basisu::cFlagThreaded;
    size_t size{};
    void* data{};

    const ea::string extension = GetExtension(input.inputFileName_);
    if (extension == ".hdr" || extension == ".exr")
    {
        basisu::vector<basisu::imagef> images(1);
        if (!basisu::load_image_hdr(input.inputFileName_.c_str(), images[0]))
        {
            URHO3D_LOGERROR("Failed to load HDR image '{}'", input.inputFileName_);
            return false;
        }

        flags |= basisu::uastc_hdr_4x4_codec_options::cDefaultLevel;
        data = basisu::basis_compress2(basist::basis_tex_format::cUASTC_HDR_4x4, images, flags, -1, -1, &size);
    }
    else
    {
        const auto image = MakeShared<Image>(context_);
        if (!image->LoadFile(input.inputFileName_))
            return false;

        if (image->IsCompressed() || image->GetDepth() > 1)
        {
            URHO3D_LOGERROR("Compression is not supported for image '{}' of this type", input.resourceName_);
            return false;
        }

        // RGBA changes the meaning of 1 and 2 component images, for example gray UI masks.
        if (image->GetComponents() < 3)
            return true;

        const SharedPtr<Image> rgba = image->ConvertToRGBA();
        if (!rgba)
            return false;

        if (sRGB_)
            flags |= basisu::cFlagSRGB;

        const auto mode = codec_ == Codec::ETC1S ? basist::basis_tex_format::cETC1S
                                                 : basist::basis_tex_format::cUASTC_LDR_4x4;
        // The low bits of the flags are the quality. Zero is the lowest quality.
        flags |= codec_ == Codec::ETC1S ? 128u : basisu::cPackUASTCLevelDefault;

        data = basisu::basis_compress2(mode, rgba->GetData(), rgba->GetWidth(), rgba->GetHeight(), rgba->GetWidth(),
            flags, -1, -1, &size);
    }

    if (!data)
    {
        URHO3D_LOGERROR("Failed to compress texture '{}'", input.resourceName_);
        return false;
    }
    const auto dataGuard = ea::make_finally([&] { basisu::basis_free_data(data); });

    auto fs = GetSubsystem<FileSystem>();
    fs->CreateDirsRecursive(GetPath(outputFileName));

    File file(context_, outputFileName, FILE_WRITE);
    if (!file.IsOpen() || file.Write(data, size) != size)
    {
        URHO3D_LOGERROR("Failed to write compressed texture '{}'", outputFileName);
        return false;
    }

    return true;
}

ea::string CompressTextureTransformer::FindSibling(
    const AssetTransformerInput& input, const ea::string& outputFileName) const
{
    auto fs = GetSubsystem<FileSystem>();

    const ea::string path = GetPath(input.inputFileName_);
    const ea::string name = GetFileNameAndExtension(input.inputFileName_);
    const ea::string stem = GetFileName(input.inputFileName_);

    StringVector files;
    fs->ScanDir(files, path, "", SCAN_FILES);
    for (const ea::string& file : files)
    {
        // Our own output may be next to the input if the input is the output of another transformer.
        if (file == name || GetFileName(file) != stem || path + file == outputFileName)
            continue;

        const ea::string extension = GetExtension(file);
        // Compressed sibling has priority over our output anyway.
        if (extension == ".basis" || extension == ".dds" || extension == ".ktx2")
            return path + file;

        if (extension == ".png" || extension == ".jpg" || extension == ".jpeg" || extension == ".tga"
            || extension == ".bmp" || extension == ".webp" || extension == ".hdr" || extension == ".exr")
        {
            URHO3D_LOGERROR("Textures '{}' and '{}' have the same name, neither of them is compressed",
                input.inputFileName_, path + file);
            return path + file;
        }
    }
    return EMPTY_STRING;
}

void CompressTextureTransformer::MarkRegexesDirty()
{
    fileNamePatternsRegex_.clear();
}

void CompressTextureTransformer::EnsureInitialized()
{
    if (!fileNamePatternsRegex_.empty())
        return;

    for (const ea::string& pattern : fileNamePatterns_)
    {
        try
        {
            const std::regex r{pattern.c_str(), std::regex_constants::icase};
            fileNamePatternsRegex_.push_back(r);
        }
        catch (const std::regex_error& e)
        {
            URHO3D_LOGERROR("Invalid file name regex: {}", e.what());
        }
    }
}

} // namespace Urho3D
