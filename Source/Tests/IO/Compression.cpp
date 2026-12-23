// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/IO/Compression.h>
#include <Urho3D/IO/File.h>
#include <Urho3D/IO/FileSystem.h>
#include <Urho3D/IO/PackageFile.h>
#include <Urho3D/IO/VectorBuffer.h>

TEST_CASE("Damaged compressed stream is rejected")
{
    VectorBuffer source;
    source.WriteUInt(1000);
    source.WriteUInt(2);
    source.WriteUShort(0xffff);
    source.Seek(0);

    VectorBuffer dest;
    CHECK_FALSE(DecompressStream(dest, source));
}

TEST_CASE("Damaged compressed package fails to read")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto fs = context->GetSubsystem<FileSystem>();
    const ea::string fileName = fs->GetTemporaryDir() + "rbfx-test-damaged.pak";

    VectorBuffer data;
    data.WriteFileID("ULZ4");
    data.WriteUInt(1); // Number of files
    data.WriteUInt(0); // Checksum
    data.WriteString("file");
    const unsigned offset = data.GetSize() + 3 * sizeof(unsigned);
    data.WriteUInt(offset);
    data.WriteUInt(100); // Unpacked size
    data.WriteUInt(0);
    data.WriteUInt(0); // Block of size zero
    File(context, fileName, FILE_WRITE).Write(data.GetData(), data.GetSize());

    auto package = MakeShared<PackageFile>(context);
    REQUIRE(package->Open(fileName));

    const FileIdentifier upperCase{package->GetName().to_upper(), "file"};
    CHECK(package->Exists(upperCase));
    CHECK(package->OpenFile(upperCase, FILE_READ));

    File file(context, package, "file");
    REQUIRE(file.IsOpen());

    unsigned char buffer[100]{};
    CHECK(file.Read(buffer, sizeof(buffer)) == 0);
    CHECK(file.IsEof());

    file.Close();
    fs->Delete(fileName);
}

TEST_CASE("PackageFile finds files in a search from the package root")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto fs = context->GetSubsystem<FileSystem>();
    const ea::string fileName = fs->GetTemporaryDir() + "rbfx-test-scan.pak";

    VectorBuffer data;
    data.WriteFileID("UPAK");
    data.WriteUInt(1); // Number of files
    data.WriteUInt(0); // Checksum
    data.WriteString("folder/file.txt");
    data.WriteUInt(data.GetSize() + 3 * sizeof(unsigned));
    data.WriteUInt(0); // Size
    data.WriteUInt(0);
    File(context, fileName, FILE_WRITE).Write(data.GetData(), data.GetSize());

    auto package = MakeShared<PackageFile>(context);
    REQUIRE(package->Open(fileName));
    StringVector result;
    package->Scan(result, "", "*.txt", SCAN_FILES | SCAN_RECURSIVE);
    CHECK(result == StringVector{"folder/file.txt"});

    package = nullptr;
    fs->Delete(fileName);
}
