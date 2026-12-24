// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once

#include "Urho3D/Container/ByteVector.h"
#include "Urho3D/IO/File.h"
#include "Urho3D/IO/FileSystem.h"

#ifndef _WIN32
    #include <stdlib.h>
    #include <sys/stat.h>
    #include <unistd.h>
#endif

namespace Urho3D
{

/// Move a temporary file over the destination if it was saved completely. Otherwise keep the destination.
inline bool CommitTemporaryFile(FileSystem* fileSystem, bool saved, const ea::string& temp, const ea::string& dest)
{
    const bool success = saved && fileSystem->Rename(temp, dest);
    if (!success && fileSystem->FileExists(temp))
        fileSystem->Delete(temp);
    return success;
}

/// Write a file through a temporary file. Keep the previous content if the write fails.
inline bool WriteFileThroughTemporary(Context* context, const ea::string& fileName, const ByteVector& data)
{
    ea::string destFileName = fileName;
#ifndef _WIN32
    // The rename replaces links, read-only files and permissions, so handle them here
    struct stat destInfo{};
    const bool destExists = stat(fileName.c_str(), &destInfo) == 0;
    if (destExists)
    {
        if (access(fileName.c_str(), W_OK) != 0)
            return false;
        if (char* realName = realpath(fileName.c_str(), nullptr))
        {
            destFileName = realName;
            free(realName);
        }
    }
#endif

    const ea::string tempFileName = destFileName + ".tmp";
    {
        File file(context, tempFileName, FILE_WRITE);
        file.Write(data.data(), data.size());
    }

    // Writes are buffered, so a full disk shows only as a short file after the close
    bool saved = false;
    {
        File file(context, tempFileName, FILE_READ);
        saved = file.IsOpen() && file.GetSize() == data.size();
    }
#ifndef _WIN32
    if (saved && destExists)
        chmod(tempFileName.c_str(), destInfo.st_mode & 07777);
#endif
    return CommitTemporaryFile(context->GetSubsystem<FileSystem>(), saved, tempFileName, destFileName);
}

} // namespace Urho3D
