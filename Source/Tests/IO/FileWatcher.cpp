// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/IO/File.h>
#include <Urho3D/IO/FileSystem.h>
#include <Urho3D/IO/FileWatcher.h>

#ifdef __linux__
TEST_CASE("FileWatcher does not let an unmatched move replace a newer change")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto fs = context->GetSubsystem<FileSystem>();
    const ea::string root = fs->GetTemporaryDir() + "rbfx-test-watcher-move/";
    fs->RemoveDir(root, true);
    fs->CreateDirsRecursive(root + "watched");
    fs->CreateDirsRecursive(root + "outside");
    File(context, root + "watched/out.txt", FILE_WRITE).WriteString("data");
    File(context, root + "watched/in.txt", FILE_WRITE).WriteString("data");
    File(context, root + "outside/in.txt", FILE_WRITE).WriteString("data");

    auto watcher = MakeShared<FileWatcher>(context);
    watcher->SetDelay(0.5f);
    REQUIRE(watcher->StartWatching(root + "watched", true));

    fs->Rename(root + "watched/out.txt", root + "outside/out.txt");
    File(context, root + "watched/out.txt", FILE_WRITE).WriteString("new");
    fs->Rename(root + "outside/in.txt", root + "watched/in.txt");
    fs->Delete(root + "watched/in.txt");

    ea::unordered_map<ea::string, FileChangeKind> changes;
    FileChange change;
    for (unsigned i = 0; i < 200 && changes.size() < 2; ++i)
    {
        Time::Sleep(10);
        while (watcher->GetNextChange(change))
            changes[change.fileName_] = change.kind_;
    }
    REQUIRE(changes.size() == 2);
    CHECK(changes["out.txt"] == FILECHANGE_ADDED);
    CHECK(changes["in.txt"] == FILECHANGE_REMOVED);

    watcher->StopWatching();
    fs->RemoveDir(root, true);
}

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
    ea::vector<ea::string> removed;
    const auto waitFor = [&](const ea::string& name, const ea::vector<ea::string>& reported)
    {
        FileChange change;
        for (unsigned i = 0; i < 200 && !reported.contains(name); ++i)
        {
            Time::Sleep(10);
            while (watcher->GetNextChange(change))
            {
                if (change.kind_ == FILECHANGE_ADDED)
                    added.push_back(change.fileName_);
                else if (change.kind_ == FILECHANGE_REMOVED)
                    removed.push_back(change.fileName_);
            }
        }
        return reported.contains(name);
    };

    fs->CreateDir(root + "watched/sub");
    CHECK(waitFor("sub", added));
    File(context, root + "watched/sub/new.txt", FILE_WRITE).WriteString("data");
    CHECK(waitFor("sub/new.txt", added));
    CHECK(fs->Rename(root + "outside/moved.txt", root + "watched/sub/moved.txt"));
    CHECK(waitFor("sub/moved.txt", added));
    CHECK(fs->Rename(root + "watched/sub/new.txt", root + "outside/new.txt"));
    CHECK(waitFor("sub/new.txt", removed));

    watcher->StopWatching();
    fs->RemoveDir(root, true);
}

TEST_CASE("FileWatcher reports the sources of two renames to one target")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto fs = context->GetSubsystem<FileSystem>();
    const ea::string root = fs->GetTemporaryDir() + "rbfx-test-watcher-rename/";
    fs->RemoveDir(root, true);
    fs->CreateDirsRecursive(root);
    File(context, root + "modified.txt", FILE_WRITE).WriteString("data");
    File(context, root + "other.txt", FILE_WRITE).WriteString("data");

    auto watcher = MakeShared<FileWatcher>(context);
    watcher->SetDelay(0.5f);
    REQUIRE(watcher->StartWatching(root, true));

    File(context, root + "modified.txt", FILE_WRITE).WriteString("new");
    REQUIRE(fs->Rename(root + "modified.txt", root + "target.txt"));
    REQUIRE(fs->Rename(root + "other.txt", root + "target.txt"));

    ea::unordered_map<ea::string, FileChange> changes;
    FileChange change;
    for (unsigned i = 0; i < 200 && changes.size() < 2; ++i)
    {
        Time::Sleep(10);
        while (watcher->GetNextChange(change))
            changes[change.fileName_] = change;
    }
    REQUIRE(changes.size() == 2);
    CHECK(changes["target.txt"].kind_ == FILECHANGE_RENAMED);
    CHECK(changes["target.txt"].oldFileName_ == "other.txt");
    CHECK(changes["modified.txt"].kind_ == FILECHANGE_REMOVED);

    watcher->StopWatching();
    fs->RemoveDir(root, true);
}

TEST_CASE("FileWatcher reports the last change of a file")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto fs = context->GetSubsystem<FileSystem>();
    const ea::string root = fs->GetTemporaryDir() + "rbfx-test-watcher-merge/";
    fs->RemoveDir(root, true);
    fs->CreateDirsRecursive(root);

    auto watcher = MakeShared<FileWatcher>(context);
    watcher->SetDelay(0.5f);
    REQUIRE(watcher->StartWatching(root, true));

    File(context, root + "file.txt", FILE_WRITE).WriteString("data");
    fs->Delete(root + "file.txt");

    FileChange change;
    bool reported = false;
    for (unsigned i = 0; i < 200 && !reported; ++i)
    {
        Time::Sleep(10);
        reported = watcher->GetNextChange(change);
    }
    REQUIRE(reported);
    CHECK(change.kind_ == FILECHANGE_REMOVED);

    File(context, root + "file.txt", FILE_WRITE).WriteString("data");
    fs->Delete(root + "file.txt");
    File(context, root + "file.txt", FILE_WRITE).WriteString("data");

    reported = false;
    for (unsigned i = 0; i < 200 && !reported; ++i)
    {
        Time::Sleep(10);
        reported = watcher->GetNextChange(change);
    }
    REQUIRE(reported);
    CHECK(change.kind_ == FILECHANGE_ADDED);

    watcher->StopWatching();
    fs->RemoveDir(root, true);
}
#endif
