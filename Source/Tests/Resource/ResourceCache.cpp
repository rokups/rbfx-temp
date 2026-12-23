// Copyright (c) 2023-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Texture2D.h>
#include <Urho3D/IO/FileSystem.h>
#include <Urho3D/IO/MountedDirectory.h>
#include <Urho3D/IO/MountedExternalMemory.h>
#include <Urho3D/IO/VirtualFileSystem.h>
#include <Urho3D/Resource/BinaryFile.h>
#include <Urho3D/Resource/Image.h>
#include <Urho3D/Resource/ResourceCache.h>
#include <Urho3D/Resource/ResourceEvents.h>

namespace Tests
{

TEST_CASE("ResourceCache loads resources from memory")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto vfs = context->GetSubsystem<VirtualFileSystem>();
    vfs->SetWatching(true);
    const auto resourceCache = context->GetSubsystem<ResourceCache>();
    auto mountPoint = MakeShared<MountedExternalMemory>(context, "memory");
    const MountPointGuard mountPointGuard(mountPoint);

    mountPoint->LinkMemory("path/to/file.xml", "<material/>");

    auto xmlFile = resourceCache->GetResource<XMLFile>("memory://path/to/file.xml");
    REQUIRE(xmlFile);
    CHECK(xmlFile->GetRoot().GetName() == "material");

    mountPoint->LinkMemory("path/to/file.xml", "<something_else/>");
    mountPoint->SendFileChangedEvent("path/to/file.xml");

    xmlFile = resourceCache->GetResource<XMLFile>("memory://path/to/file.xml");
    REQUIRE(xmlFile);
    CHECK(xmlFile->GetRoot().GetName() == "something_else");
}

TEST_CASE("ResourceCache prefers compressed textures with the same name")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto fs = context->GetSubsystem<FileSystem>();
    const auto vfs = context->GetSubsystem<VirtualFileSystem>();
    const auto cache = context->GetSubsystem<ResourceCache>();

    const TemporaryDir dir(context, fs->GetTemporaryDir() + "rbfx-test-texture-names/");
    const ea::string source = dir.GetPath() + "source/";
    const ea::string compiled = dir.GetPath() + "compiled/";
    fs->CreateDirsRecursive(source);
    fs->CreateDirsRecursive(compiled);
    const MountPointGuard sourceGuard(MakeShared<MountedDirectory>(context, source, EMPTY_STRING));
    const MountPointGuard compiledGuard(MakeShared<MountedDirectory>(context, compiled, EMPTY_STRING));

    const auto png = MakeShared<Image>(context);
    png->SetSize(3, 3, 4);
    png->Clear(Color::RED);
    REQUIRE(png->SavePNG(source + "Foo.png"));

    const auto copy = [&](const ea::string& from, const ea::string& to)
    {
        const auto input = cache->GetFile("Textures/Formats/" + from);
        REQUIRE(input);
        ByteVector data(input->GetSize());
        REQUIRE(input->Read(data.data(), data.size()) == data.size());
        File output(context, to, FILE_WRITE);
        REQUIRE(output.Write(data.data(), data.size()) == data.size());
    };
    copy("ETC1S.basis", compiled + "Foo.basis");
    copy("DXT1.dds", compiled + "Foo.dds");
    copy("UASTC.ktx2", compiled + "Foo.ktx2");

    const auto loadedFile = [&](const ea::string& name)
    {
        const auto image = cache->GetTempResource<Image>(name);
        REQUIRE(image);
        CHECK(image->GetName() == name);
        return GetFileNameAndExtension(image->GetAbsoluteFileName(), false);
    };

    CHECK(loadedFile("Foo.png") == "Foo.basis");
    fs->Delete(compiled + "Foo.basis");
    CHECK(loadedFile("Foo.png") == "Foo.dds");
    fs->Delete(compiled + "Foo.dds");
    CHECK(loadedFile("Foo.png") == "Foo.ktx2");

    // Missing source with a different extension
    CHECK(loadedFile("Foo.jpg") == "Foo.ktx2");
    CHECK(cache->Exists("Foo.jpg"));
    const auto texture = cache->GetResource<Texture2D>("Foo.jpg");
    REQUIRE(texture);
    CHECK(texture->GetName() == "Foo.jpg");

    // Source file and non-texture resources are not redirected
    CHECK(cache->GetFile("Foo.png")->GetAbsoluteName().ends_with("Foo.png"));
    const auto binary = cache->GetTempResource<BinaryFile>("Foo.png");
    REQUIRE(binary);
    CHECK(binary->GetAbsoluteFileName().ends_with("Foo.png"));
    REQUIRE(fs->Copy(source + "Foo.png", source + "Foo.xml"));
    CHECK(cache->GetFile("Foo.xml")->GetAbsoluteName().ends_with("Foo.xml"));
    CHECK_FALSE(cache->GetTempResource<Image>("Bar.ktx2", false));

    // File changes of the compressed file reload the resource
    const auto sendFileChanged = [&](const ea::string& name)
    {
        VariantMap eventData;
        eventData[FileChanged::P_RESOURCENAME] = name;
        cache->SendEvent(E_FILECHANGED, eventData);
    };

    fs->Delete(compiled + "Foo.ktx2");
    const auto image = cache->GetResource<Image>("Foo.png");
    REQUIRE(image);
    CHECK(image->GetWidth() == 3);

    copy("UASTC.ktx2", compiled + "Foo.ktx2");
    sendFileChanged("Foo.ktx2");
    CHECK(image->GetWidth() != 3);
    CHECK(image->GetAbsoluteFileName().ends_with("Foo.ktx2"));
    CHECK(cache->Exists("Foo.png"));

    fs->Delete(compiled + "Foo.ktx2");
    sendFileChanged("Foo.ktx2");
    CHECK(image->GetWidth() == 3);
    CHECK(image->GetAbsoluteFileName().ends_with("Foo.png"));

    copy("UASTC.ktx2", compiled + "Foo.ktx2");
    fs->Delete(source + "Foo.png");
    CHECK(cache->Exists("Foo.png"));

    cache->ReleaseResource<Image>("Foo.png", true);
    cache->ReleaseResource<Texture2D>("Foo.jpg", true);
}

} // namespace Tests
