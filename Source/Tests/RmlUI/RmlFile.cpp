// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "RmlUtils.h"

#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/FileInterface.h>

#include <cstdio>

TEST_CASE("RML file seeks from the end")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    Tests::ScopedRmlFiles files(context);
    files.files_->LinkMemory("data.txt", "abcdef");

    Rml::FileInterface* fileInterface = Rml::GetFileInterface();
    const Rml::FileHandle file = fileInterface->Open("rmltest://data.txt");
    REQUIRE(file);

    CHECK(fileInterface->Seek(file, -2, SEEK_END));
    CHECK(fileInterface->Tell(file) == 4);

    fileInterface->Close(file);
}
