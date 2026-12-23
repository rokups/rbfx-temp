// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/IO/File.h>
#include <Urho3D/IO/FileSystem.h>
#include <Urho3D/IO/PackageFile.h>

TEST_CASE("PackageFile reads the RPAK format and rejects a damaged header")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto* fs = context->GetSubsystem<FileSystem>();
    const ea::string fileName = fs->GetTemporaryDir() + "rbfx-test-package.pak";

    const auto open = [&](unsigned version, long long fileListOffset)
    {
        File file(context, fileName, FILE_WRITE);
        file.WriteFileID("RPAK");
        file.WriteUInt(1); // Number of files
        file.WriteUInt(0); // Checksum
        file.WriteUInt(version);
        file.WriteInt64(fileListOffset);
        file.WriteUInt(0x01020304); // Data at the offset 24
        file.WriteString("a.bin");
        file.WriteUInt(24);
        file.WriteUInt(4);
        file.WriteUInt(0);
        file.Close();
        return MakeShared<PackageFile>(context)->Open(fileName);
    };

    CHECK(open(0, 28));
    CHECK_FALSE(open(1, 28));
    CHECK_FALSE(open(0, -1));
    CHECK_FALSE(open(0, 1000));
    CHECK_FALSE(open(0, (1ll << 32) + 28));
    fs->Delete(fileName);
}
