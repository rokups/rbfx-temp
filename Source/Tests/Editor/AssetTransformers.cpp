// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.

#include "../CommonUtils.h"

#include <Editor/Assets/DilateTextureTransformer.h>
#include <Editor/Assets/ModelImporter.h>

#include <Urho3D/Graphics/Animation.h>
#include <Urho3D/IO/File.h>
#include <Urho3D/IO/FileSystem.h>
#include <Urho3D/Resource/Image.h>

namespace
{

class TestModelImporter : public ModelImporter
{
public:
    using ModelImporter::ModelImporter;
    using ModelImporter::ResetRootMotion;
    using ModelImporter::ResetRootMotionInfo;
};

} // namespace

TEST_CASE("Model importer removes the linear root motion")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    // The root moves 2 units per second on X and jumps on Y. The clip does not start at zero and is not 1 second long.
    auto animation = MakeShared<Animation>(context);
    animation->SetLength(3.0f);
    animation->AddMetadata(AnimationMetadata::ParentTracks, StringVariantMap{{"Root", ""}});
    AnimationTrack* track = animation->CreateTrack("Root");
    track->channelMask_ = CHANNEL_POSITION;
    for (const Vector4& key : {Vector4{1, 5, 0, 0}, Vector4{1.5f, 6, 1, 0}, Vector4{2, 7, 2, 0}, Vector4{3, 9, 0, 0}})
        track->AddKeyFrame(AnimationKeyFrame{key.x_, Vector3{key.y_, key.z_, key.w_}});

    TestModelImporter::ResetRootMotionInfo info;
    info.positionWeight_ = Vector3::ONE;
    MakeShared<TestModelImporter>(context)->ResetRootMotion(*animation, info);

    const auto& keyFrames = animation->GetTrack(ea::string("Root"))->keyFrames_;
    REQUIRE(keyFrames.size() == 4);
    CHECK(keyFrames[0].position_.Equals({5, 0, 0}, 0.001f));
    CHECK(keyFrames[1].position_.Equals({5, 1, 0}, 0.001f));
    CHECK(keyFrames[2].position_.Equals({5, 2, 0}, 0.001f));
    CHECK(keyFrames[3].position_.Equals({5, 0, 0}, 0.001f));
}

TEST_CASE("Dilate transformer changes a source file only when needed")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto fs = context->GetSubsystem<FileSystem>();
    const TemporaryDir directory(context, fs->GetTemporaryDir() + "rbfx-test-dilate/");
    const ea::string fileName = directory.GetPath() + "Image.png";

    // The bytes after the image are not part of PNG, so each new save removes them
    const auto addTail = [&]
    {
        File file(context, fileName, FILE_READWRITE);
        file.Seek(file.GetSize());
        file.WriteUInt(0x12345678);
        return file.GetSize();
    };

    const auto execute = [&](AssetTransformerOutput& output)
    {
        const AssetTransformerInput input{false, {}, "Image.png", fileName, 0};
        return MakeShared<DilateTextureTransformer>(context)->Execute(input, output, {});
    };

    Image image(context);
    image.SetSize(2, 1, 4);
    image.SetPixel(0, 0, Color::RED);
    image.SetPixel(1, 0, Color::TRANSPARENT_BLACK);
    REQUIRE(image.SavePNG(fileName));

    AssetTransformerOutput firstOutput;
    REQUIRE(execute(firstOutput));
    CHECK(firstOutput.sourceModified_);
    Image dilated(context);
    REQUIRE(dilated.LoadFile(FileIdentifier{fileName}));
    CHECK(dilated.GetPixel(1, 0).Equals(Color{1.0f, 0.0f, 0.0f, 0.0f}));

    const unsigned size = addTail();
    AssetTransformerOutput secondOutput;
    REQUIRE(execute(secondOutput));
    CHECK_FALSE(secondOutput.sourceModified_);
    CHECK(File(context, fileName).GetSize() == size);
}

TEST_CASE("Dilate transformer keeps a 16-bit source file")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto fs = context->GetSubsystem<FileSystem>();
    const TemporaryDir directory(context, fs->GetTemporaryDir() + "rbfx-test-dilate/");
    const ea::string fileName = directory.GetPath() + "Image.png";

    // 2x1 pixels with 16 bits per channel: opaque red and transparent black
    const ByteVector png{0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00,
        0x00, 0x02, 0x00, 0x00, 0x00, 0x01, 0x10, 0x06, 0x00, 0x00, 0x00, 0xa4, 0xb2, 0xa3, 0xc9, 0x00, 0x00,
        0x00, 0x14, 0x49, 0x44, 0x41, 0x54, 0x78, 0xda, 0x63, 0xf8, 0xff, 0x5f, 0xc8, 0x84, 0x81, 0xe1, 0xff,
        0x7f, 0x06, 0x28, 0x00, 0x00, 0x35, 0x7f, 0x04, 0x43, 0xc1, 0x73, 0x54, 0x3d, 0x00, 0x00, 0x00, 0x00,
        0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82};
    File(context, fileName, FILE_WRITE).Write(png.data(), png.size());

    AssetTransformerOutput output;
    const AssetTransformerInput input{false, {}, "Image.png", fileName, 0};
    CHECK(MakeShared<DilateTextureTransformer>(context)->Execute(input, output, {}));
    CHECK_FALSE(output.sourceModified_);

    File file(context, fileName);
    CHECK(file.ReadBinary() == png);
}
