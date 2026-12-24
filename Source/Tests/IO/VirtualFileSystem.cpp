// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/IO/FileSystem.h>
#include <Urho3D/IO/MemoryBuffer.h>
#include <Urho3D/IO/MountedDirectory.h>
#include <Urho3D/IO/MountedExternalMemory.h>
#include <Urho3D/IO/VirtualFileSystem.h>

TEST_CASE("FileIdentifier tests")
{
    REQUIRE(!FileIdentifier::Empty);
}

TEST_CASE("VirtualFileSystem has mount points")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto vfs = context->GetSubsystem<VirtualFileSystem>();

    auto numMountPoints = vfs->NumMountPoints();
    CHECK(numMountPoints > 0);
    for (unsigned i = 0; i < numMountPoints; ++i)
    {
        auto mountPoint = vfs->GetMountPoint(i);
        CHECK(mountPoint);
    }
}

TEST_CASE("VirtualFileSystem can read and write text")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto vfs = context->GetSubsystem<VirtualFileSystem>();

    const TemporaryDir dir{context, context->GetSubsystem<FileSystem>()->GetTemporaryDir() + "rbfx-tests-vfs"};
    auto mountPoint = MakeShared<MountedDirectory>(context, dir.GetPath(), "temp");
    const MountPointGuard mountPointGuard(mountPoint);

    FileIdentifier fileId{"temp", "test_file.txt"};
    ea::string testString{"BlaBla\xE2\x82\xAC"};
    REQUIRE(vfs->WriteAllText(fileId, testString));

    auto restoredText = vfs->ReadAllText(fileId);
    REQUIRE(testString == restoredText);
}

TEST_CASE("VirtualFileSystem removes only full dot segments from a name")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto vfs = context->GetSubsystem<VirtualFileSystem>();

    const auto canonical = [&](const ea::string& name)
    { return vfs->GetCanonicalIdentifier(FileIdentifier{"conf", name}).fileName_; };

    CHECK(canonical(".....///x") == "...../x");
    CHECK(canonical("a/../b") == "b");
    CHECK(canonical("..") == "");
    CHECK(canonical("../../x") == "x");
    CHECK(canonical(" ../x") == "x");
    CHECK(canonical("./x") == "x");
    CHECK(canonical("Data./x.png") == "Data./x.png");
    CHECK(canonical("a\\..\\..\\x") == "x");
}

TEST_CASE("MountedExternalMemory does not write to read-only memory")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto mountPoint = MakeShared<MountedExternalMemory>(context, "memory");

    const ea::string data = "data";
    MemoryBuffer buffer{data};
    buffer.ReadUByte();
    mountPoint->LinkMemory("file", buffer);

    const auto file = mountPoint->OpenFile(FileIdentifier{"memory", "file"}, FILE_READ);
    REQUIRE(file);
    CHECK(file->Tell() == 0);
    CHECK(file->Write("x", 1) == 0);
    CHECK(data == "data");
    CHECK_FALSE(mountPoint->OpenFile(FileIdentifier{"memory", "file"}, FILE_READWRITE));
}
