// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/LibraryInfo.h>

TEST_CASE("Library has a revision")
{
    CHECK(ea::string(Urho3D::GetRevision()) != "");
}
