// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/IO/FileSystem.h>
#include <Urho3D/UI/FileSelector.h>

TEST_CASE("FileSelector uses the first filter for an index past the end")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto selector = MakeShared<FileSelector>(context);

    selector->SetFilters({"*.xml", "*.json"}, 2);

    CHECK(selector->GetFilter() == "*.xml");
}

TEST_CASE("FileSelector clears the file name only on a path change")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const ea::string path = context->GetSubsystem<FileSystem>()->GetCurrentDir();
    auto selector = MakeShared<FileSelector>(context);
    selector->SetPath(path);
    selector->SetFileName("save.xml");

    selector->SetFilters({"*.xml"}, 0);
    CHECK(selector->GetFileName() == "save.xml");

    selector->SetPath(path);
    CHECK(selector->GetFileName() == "save.xml");

    selector->SetPath(GetParentPath(AddTrailingSlash(path)));
    CHECK(selector->GetFileName().empty());
}
