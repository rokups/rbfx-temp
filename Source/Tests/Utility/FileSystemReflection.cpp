// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.

#include "../CommonUtils.h"

#include <Urho3D/Core/Timer.h>
#include <Urho3D/IO/File.h>
#include <Urho3D/IO/FileSystem.h>
#include <Urho3D/Utility/FileSystemReflection.h>

namespace
{

ea::string Dump(const FileSystemEntry& entry)
{
    ea::string result = Format("{} {} {} {} {} {} {}(", entry.localName_, entry.resourceName_, entry.absolutePath_,
        entry.isFile_, entry.isDirectory_, entry.isFileAmbiguous_, entry.directoryIndex_);
    for (const FileSystemEntry& child : entry.children_)
    {
        CHECK(child.parent_ == &entry);
        CHECK(entry.FindChild(child.localName_) == &child);
        result += Dump(child);
    }
    return result + ")";
}

}

TEST_CASE("File system reflection updates the changed entries like a full scan")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto fs = context->GetSubsystem<FileSystem>();

    const TemporaryDir dir{context, fs->GetTemporaryDir() + "FileSystemReflection/"};
    const StringVector roots{dir.GetPath() + "A/", dir.GetPath() + "B/"};

    const auto write = [&](const ea::string& fileName)
    {
        fs->CreateDirsRecursive(GetPath(dir.GetPath() + fileName));
        File{context, dir.GetPath() + fileName, FILE_WRITE}.Close();
    };

    write("A/Shadow.txt");
    write("B/Shadow.txt");
    write("A/Old/File.txt");
    write("A/Deleted/Sub/File.txt");
    write("B/Deleted.txt");

    auto reflection = MakeShared<FileSystemReflection>(context, roots);
    reflection->Update();

    ea::vector<ea::string> updated;
    reflection->OnResourceUpdated.Subscribe(reflection.Get(),
        [&](FileSystemReflection*, const FileSystemEntry& entry) { updated.push_back(entry.resourceName_); });

    fs->Delete(dir.GetPath() + "A/Shadow.txt");
    fs->Rename(dir.GetPath() + "A/Old", dir.GetPath() + "A/New");
    fs->RemoveDir(dir.GetPath() + "A/Deleted", true);
    write("B/Added/Sub/File.txt");
    write("A/Added.txt");
    write("A/.Hidden");

    // The file watcher delays the changes by one second
    for (unsigned i = 0; i < 30; ++i)
    {
        Time::Sleep(100);
        reflection->Update();
    }

    auto expected = MakeShared<FileSystemReflection>(context, roots);
    expected->Update();

    CHECK(Dump(reflection->GetRoot()) == Dump(expected->GetRoot()));
    CHECK(reflection->FindEntry("New/File.txt"));
    CHECK_FALSE(reflection->FindEntry("Old/File.txt"));
    CHECK_FALSE(reflection->GetRoot().FindChild("Old"));
    CHECK(updated.contains("Shadow.txt"));
    CHECK(updated.contains("New/File.txt"));
    CHECK(updated.contains("Added/Sub/File.txt"));
}

TEST_CASE("File system reflection scans all directories when the watcher loses changes")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto fs = context->GetSubsystem<FileSystem>();

    const TemporaryDir dir{context, fs->GetTemporaryDir() + "FileSystemReflectionLost/"};
    const StringVector roots{dir.GetPath()};

    auto reflection = MakeShared<FileSystemReflection>(context, roots);
    reflection->Update();

    MultiFileWatcher& watcher = reflection->GetFileWatcher();
    watcher.SetDelay(0.0f);
    fs->CreateDir(dir.GetPath() + "Lost");
    File{context, dir.GetPath() + "Lost/File.txt", FILE_WRITE}.Close();

    // Take the changes away from the reflection, as an overflow of the queue does
    Time::Sleep(500);
    FileChange change;
    while (watcher.GetNextChange(change))
        ;
    watcher.GetWatchers().front()->AddChange({FILECHANGE_MODIFIED, EMPTY_STRING, EMPTY_STRING});
    reflection->Update();

    CHECK(reflection->FindEntry("Lost/File.txt"));
}
