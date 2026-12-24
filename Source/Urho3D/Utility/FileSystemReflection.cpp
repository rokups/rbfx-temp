// Copyright (c) 2017-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "Urho3D/Precompiled.h"

#include "Urho3D/IO/FileSystem.h"
#include "Urho3D/Utility/FileSystemReflection.h"

#include <EASTL/algorithm.h>
#include <EASTL/sort.h>
#include <EASTL/tuple.h>

#include "Urho3D/DebugNew.h"

namespace Urho3D
{

namespace
{

bool CompareEntries(const ea::string& lhs, const ea::string& rhs, bool filesFirst)
{
    const auto compare = [filesFirst](char lhs, char rhs)
    {
        return ea::make_tuple((lhs != '/') != filesFirst, lhs)
            < ea::make_tuple((rhs != '/') != filesFirst, rhs);
    };
    return ea::lexicographical_compare(lhs.begin(), lhs.end(), rhs.begin(), rhs.end(), compare);
}

}

bool FileSystemEntry::ComparePathFilesFirst(const ea::string& lhs, const ea::string& rhs)
{
    return CompareEntries(lhs, rhs, true);
}

bool FileSystemEntry::ComparePathDirectoriesFirst(const ea::string& lhs, const ea::string& rhs)
{
    return CompareEntries(lhs, rhs, false);
}

bool FileSystemEntry::CompareFilesFirst(const FileSystemEntry& lhs, const FileSystemEntry& rhs)
{
    return ComparePathFilesFirst(lhs.resourceName_, rhs.resourceName_);
}

bool FileSystemEntry::CompareDirectoriesFirst(const FileSystemEntry& lhs, const FileSystemEntry& rhs)
{
    return ComparePathDirectoriesFirst(lhs.resourceName_, rhs.resourceName_);
}

const FileSystemEntry* FileSystemEntry::FindChild(const ea::string& name) const
{
    // The reflection keeps children sorted
    const auto iter = ea::lower_bound(children_.begin(), children_.end(), name,
        [](const FileSystemEntry& child, const ea::string& name)
    { return ComparePathDirectoriesFirst(child.localName_, name); });
    return iter != children_.end() && iter->localName_ == name ? &*iter : nullptr;
}

FileSystemReflection::FileSystemReflection(Context* context, const StringVector& directories)
    : Object(context)
    , directories_(directories)
    , fileWatcher_(MakeShared<MultiFileWatcher>(context_))
{
    for (const ea::string& dir : directories_)
        fileWatcher_->StartWatching(dir, true);
}

FileSystemReflection::~FileSystemReflection()
{
}

void FileSystemReflection::Update()
{
    ea::vector<ea::string> changedPaths;
    FileChange change;
    while (fileWatcher_->GetNextChange(change))
    {
        // The watcher lost changes
        if (change.fileName_.empty())
        {
            treeDirty_ = true;
            continue;
        }

        updatedResources_.insert(change.fileName_);
        if (change.kind_ == FILECHANGE_ADDED || change.kind_ == FILECHANGE_REMOVED || change.kind_ == FILECHANGE_RENAMED)
        {
            changedPaths.push_back(change.fileName_);
#ifdef __APPLE__
            // MacFileWatcher reports only files, so the changed directories are unknown
            treeDirty_ = true;
#endif
        }
        if (!change.oldFileName_.empty())
        {
            changedPaths.push_back(change.oldFileName_);
            // A case-insensitive file system still finds the old name of such a rename
            if (change.oldFileName_.comparei(change.fileName_) == 0)
                treeDirty_ = true;
        }
    }

    if (treeDirty_)
        UpdateEntryTree();
    else if (!changedPaths.empty())
    {
        for (const ea::string& path : changedPaths)
            RefreshEntry(path);
        CommitEntryTree();
    }

    for (const ea::string& resourceName : updatedResources_)
    {
        if (const FileSystemEntry* entry = FindEntry(resourceName))
            OnResourceUpdated(this, *entry);
    }
    updatedResources_.clear();
}

const FileSystemEntry* FileSystemReflection::FindEntry(const ea::string& name) const
{
    const auto iter = index_.find(name);
    return iter != index_.end() ? iter->second : nullptr;
}

void FileSystemReflection::UpdateEntryTree()
{
    ea::vector<FileSystemEntry> entries;
    unsigned index = 0;
    for (const ea::string& resourceDir : directories_)
        ScanRootDirectory(resourceDir, entries, index++);

    CollectAddedFiles(root_, entries);

    ea::sort(entries.begin(), entries.end(), FileSystemEntry::CompareDirectoriesFirst);
    const ea::vector<FileSystemEntry> mergedEntries = MergeEntries(entries);

    FileSystemEntry root;
    root.owner_ = this;
    for (const FileSystemEntry& entry : mergedEntries)
        AppendEntry(root, entry);

    root_ = ea::move(root);
    treeDirty_ = false;
    CommitEntryTree();
}

void FileSystemReflection::CommitEntryTree()
{
    root_.FillParents();

    index_.clear();
    root_.ForEach([&](const FileSystemEntry& entry)
    {
        index_[entry.resourceName_] = &entry;
    });

    OnListUpdated(this);
}

void FileSystemReflection::RefreshEntry(const ea::string& path)
{
    auto fs = GetSubsystem<FileSystem>();

    // shortcut: a dot marks hidden entries, the hidden attribute of Windows shows only after a full scan
    const StringVector parts = path.split('/');
    if (ea::any_of(parts.begin(), parts.end(), [](const ea::string& part) { return part.starts_with("."); }))
        return;

    FileSystemEntry* parent = &root_;
    ea::string resourceName;
    for (unsigned i = 0; i < parts.size(); ++i)
    {
        if (i != 0)
            resourceName += '/';
        resourceName += parts[i];

        auto& children = parent->children_;
        const auto iter = ea::lower_bound(children.begin(), children.end(), parts[i],
            [](const FileSystemEntry& child, const ea::string& name)
        { return FileSystemEntry::ComparePathDirectoriesFirst(child.localName_, name); });
        const bool found = iter != children.end() && iter->localName_ == parts[i];

        // Descend while the parent directories of the changed entry exist both in the tree and on the disk
        const auto isDirectory = [&](const ea::string& dir) { return fs->DirExists(dir + resourceName); };
        if (i + 1 < parts.size() && found && iter->isDirectory_
            && ea::any_of(directories_.begin(), directories_.end(), isDirectory))
        {
            parent = &*iter;
            continue;
        }

        ea::vector<FileSystemEntry> entries;
        unsigned index = 0;
        for (const ea::string& resourceDir : directories_)
        {
            if (AddScannedEntry(resourceDir, resourceName, entries, index))
                ScanRootDirectory(resourceDir, entries, index, resourceName + "/");
            ++index;
        }

        ea::sort(entries.begin(), entries.end(), FileSystemEntry::CompareDirectoriesFirst);
        const ea::vector<FileSystemEntry> mergedEntries = MergeEntries(entries);
        CollectAddedFiles(found ? *iter : FileSystemEntry{}, mergedEntries);

        if (mergedEntries.empty())
        {
            if (found)
                children.erase(iter);
            return;
        }

        FileSystemEntry subtree = mergedEntries.front();
        subtree.localName_ = parts[i];
        for (unsigned j = 1; j < mergedEntries.size(); ++j)
            AppendEntry(subtree, mergedEntries[j], i + 1);

        if (found)
            *iter = ea::move(subtree);
        else
            children.insert(iter, ea::move(subtree));
        return;
    }
}

void FileSystemReflection::ScanRootDirectory(const ea::string& resourceDir,
    ea::vector<FileSystemEntry>& entries, unsigned index, const ea::string& prefix)
{
    auto fs = GetSubsystem<FileSystem>();

    StringVector files;
    fs->ScanDir(files, resourceDir + prefix, "", SCAN_FILES | SCAN_DIRS | SCAN_RECURSIVE);
    for (const ea::string& fileName : files)
        AddScannedEntry(resourceDir, prefix + fileName, entries, index);
}

bool FileSystemReflection::AddScannedEntry(const ea::string& resourceDir, const ea::string& resourceName,
    ea::vector<FileSystemEntry>& entries, unsigned index)
{
    auto fs = GetSubsystem<FileSystem>();

    if (resourceName.ends_with(".") || resourceName.ends_with(".."))
        return false;

    FileSystemEntry entry;
    entry.owner_ = this;
    entry.absolutePath_ = resourceDir + resourceName;
    entry.resourceName_ = resourceName;
    entry.isFile_ = fs->FileExists(entry.absolutePath_);
    entry.isDirectory_ = fs->DirExists(entry.absolutePath_);
    entry.directoryIndex_ = index;

    if (entry.isFile_ || entry.isDirectory_)
        entries.push_back(entry);
    return entry.isDirectory_;
}

void FileSystemReflection::CollectAddedFiles(const FileSystemEntry& oldRoot,
    const ea::vector<FileSystemEntry>& entries)
{
    ea::unordered_set<ea::string> previousResources;
    oldRoot.ForEach([&](const FileSystemEntry& entry)
    {
        previousResources.insert(entry.resourceName_);
    });

    for (const FileSystemEntry& entry : entries)
    {
        if (entry.isFile_ && !previousResources.contains(entry.resourceName_))
            updatedResources_.insert(entry.resourceName_);
    }
}

ea::vector<FileSystemEntry> FileSystemReflection::MergeEntries(ea::vector<FileSystemEntry>& entries) const
{
    ea::vector<FileSystemEntry> mergedEntries;
    for (const FileSystemEntry& entry : entries)
    {
        if (!mergedEntries.empty() && mergedEntries.back().resourceName_ == entry.resourceName_)
        {
            auto& exitsingEntry = mergedEntries.back();
            if (entry.isFile_ && exitsingEntry.isFile_)
                exitsingEntry.isFileAmbiguous_ = true;
            if (entry.isFile_)
                exitsingEntry.isFile_ = true;
            if (entry.isDirectory_)
                exitsingEntry.isDirectory_ = true;
            if (exitsingEntry.directoryIndex_ > entry.directoryIndex_)
            {
                exitsingEntry.directoryIndex_ = entry.directoryIndex_;
                exitsingEntry.absolutePath_ = entry.absolutePath_;
            }
        }
        else
            mergedEntries.push_back(entry);
    }
    return mergedEntries;
}

void FileSystemReflection::AppendEntry(FileSystemEntry& root, const FileSystemEntry& entry, unsigned firstPart)
{
    const auto pathParts = entry.resourceName_.split('/');

    FileSystemEntry* currentEntry = &root;
    for (unsigned i = firstPart; i < pathParts.size(); ++i)
    {
        const ea::string localName = pathParts[i];
        if (currentEntry->children_.empty() || currentEntry->children_.back().localName_ != localName)
        {
            auto& entryCopy = currentEntry->children_.emplace_back(entry);
            entryCopy.localName_ = localName;
        }

        currentEntry = &currentEntry->children_.back();
    }
}

}
