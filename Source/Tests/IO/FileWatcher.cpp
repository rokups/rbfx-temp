// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/IO/File.h>
#include <Urho3D/IO/FileSystem.h>
#include <Urho3D/IO/FileWatcher.h>

#ifdef __linux__
TEST_CASE("FileWatcher reports files in new folders and moved in files")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto fs = context->GetSubsystem<FileSystem>();
    const ea::string root = fs->GetTemporaryDir() + "rbfx-test-watcher/";
    fs->RemoveDir(root, true);
    fs->CreateDirsRecursive(root + "watched");
    fs->CreateDirsRecursive(root + "outside");
    File(context, root + "outside/moved.txt", FILE_WRITE).WriteString("data");

    auto watcher = MakeShared<FileWatcher>(context);
    watcher->SetDelay(0.0f);
    REQUIRE(watcher->StartWatching(root + "watched", true));

    ea::vector<ea::string> added;
    const auto waitFor = [&](const ea::string& name)
    {
        FileChange change;
        for (unsigned i = 0; i < 200 && !added.contains(name); ++i)
        {
            Time::Sleep(10);
            while (watcher->GetNextChange(change))
            {
                if (change.kind_ == FILECHANGE_ADDED)
                    added.push_back(change.fileName_);
            }
        }
        return added.contains(name);
    };

    fs->CreateDir(root + "watched/sub");
    CHECK(waitFor("sub"));
    File(context, root + "watched/sub/new.txt", FILE_WRITE).WriteString("data");
    CHECK(waitFor("sub/new.txt"));
    CHECK(fs->Rename(root + "outside/moved.txt", root + "watched/sub/moved.txt"));
    CHECK(waitFor("sub/moved.txt"));

    watcher->StopWatching();
    fs->RemoveDir(root, true);
}
#endif
