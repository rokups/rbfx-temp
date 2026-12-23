// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once

#include "Urho3D/IO/FileSystem.h"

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

} // namespace Urho3D
