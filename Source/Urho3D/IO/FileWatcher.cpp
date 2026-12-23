// Copyright (c) 2008-2022 the Urho3D project.
// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "Urho3D/Precompiled.h"

#include "Urho3D/IO/File.h"
#include "Urho3D/IO/FileSystem.h"
#include "Urho3D/IO/FileWatcher.h"
#include "Urho3D/IO/Log.h"
#include "Urho3D/Core/Profiler.h"

#ifdef _WIN32
#include <windows.h>
#elif __linux__
#include <sys/inotify.h>
#include <sys/ioctl.h>
extern "C"
{
// Need read/close for inotify
#include <unistd.h>
}
#elif defined(__APPLE__) && !defined(IOS) && !defined(TVOS)
#include <cstdlib>
extern "C"
{
#include "Urho3D/IO/MacFileWatcher.h"
}
#endif

namespace Urho3D
{
#ifndef __APPLE__
static const unsigned BUFFERSIZE = 4096;
#endif

FileWatcher::FileWatcher(Context* context) :
    Object(context),
    fileSystem_(GetSubsystem<FileSystem>()),
    delay_(1.0f),
    watchSubDirs_(false)
{
#ifdef URHO3D_FILEWATCHER
#ifdef __linux__
    watchHandle_ = inotify_init();
#elif defined(__APPLE__) && !defined(IOS) && !defined(TVOS)
    supported_ = IsFileWatcherSupported();
#endif
#endif
}

FileWatcher::~FileWatcher()
{
    StopWatching();
#ifdef URHO3D_FILEWATCHER
#ifdef __linux__
    close(watchHandle_);
#endif
#endif
}

bool FileWatcher::StartWatching(const ea::string& pathName, bool watchSubDirs)
{
    if (!fileSystem_)
    {
        URHO3D_LOGERROR("No FileSystem, can not start watching");
        return false;
    }

    // Stop any previous watching
    StopWatching();

    SetName("Watcher for " + pathName);

#if defined(URHO3D_FILEWATCHER) && defined(URHO3D_THREADING)
#ifdef _WIN32
    ea::string nativePath = GetNativePath(RemoveTrailingSlash(pathName));

    dirHandle_ = (void*)CreateFileW(
        MultiByteToWide(nativePath).c_str(),
        FILE_LIST_DIRECTORY,
        FILE_SHARE_WRITE | FILE_SHARE_READ | FILE_SHARE_DELETE,
        nullptr,
        OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS,
        nullptr);

    if (dirHandle_ != INVALID_HANDLE_VALUE)
    {
        path_ = AddTrailingSlash(pathName);
        watchSubDirs_ = watchSubDirs;
        Run();

        URHO3D_LOGDEBUG("Started watching path " + pathName);
        return true;
    }
    else
    {
        URHO3D_LOGERROR("Failed to start watching path " + pathName);
        return false;
    }
#elif defined(__linux__)
    path_ = AddTrailingSlash(pathName);
    watchSubDirs_ = watchSubDirs;

    if (!AddWatches(EMPTY_STRING))
    {
        URHO3D_LOGERROR("Failed to start watching path " + pathName);
        path_.clear();
        return false;
    }
    else
    {
        Run();

        URHO3D_LOGDEBUG("Started watching path " + pathName);
        return true;
    }
#elif defined(__APPLE__) && !defined(IOS) && !defined(TVOS)
    if (!supported_)
    {
        URHO3D_LOGERROR("Individual file watching not supported by this OS version, can not start watching path " + pathName);
        return false;
    }

    watcher_ = CreateFileWatcher(pathName.c_str(), watchSubDirs);
    if (watcher_)
    {
        path_ = AddTrailingSlash(pathName);
        watchSubDirs_ = watchSubDirs;
        Run();

        URHO3D_LOGDEBUG("Started watching path " + pathName);
        return true;
    }
    else
    {
        URHO3D_LOGERROR("Failed to start watching path " + pathName);
        return false;
    }
#else
    URHO3D_LOGERROR("FileWatcher not implemented, can not start watching path " + pathName);
    return false;
#endif
#else
    URHO3D_LOGDEBUG("FileWatcher feature not enabled");
    return false;
#endif
}

#ifdef __linux__
bool FileWatcher::AddWatches(const ea::string& dirName)
{
    const unsigned flags = IN_CREATE | IN_DELETE | IN_MODIFY | IN_ATTRIB | IN_MOVED_FROM | IN_MOVED_TO;
    const int handle = inotify_add_watch(watchHandle_, (path_ + dirName).c_str(), flags);
    if (handle < 0)
        return false;

    // Store the directory to reconstruct the path later from inotify
    dirHandle_[handle] = dirName;

    if (watchSubDirs_)
    {
        ea::vector<ea::string> subDirs;
        fileSystem_->ScanDir(subDirs, path_ + dirName, "*", SCAN_DIRS | SCAN_RECURSIVE);

        for (const ea::string& subDir : subDirs)
        {
            const ea::string subDirName = AddTrailingSlash(dirName + subDir);

            // Don't watch ./ or ../ sub-directories
            if (subDirName.ends_with("./"))
                continue;

            const int subHandle = inotify_add_watch(watchHandle_, (path_ + subDirName).c_str(), flags);
            if (subHandle < 0)
                URHO3D_LOGERROR("Failed to start watching subdirectory path " + path_ + subDirName);
            else
                dirHandle_[subHandle] = subDirName;
        }
    }
    return true;
}
#endif

void FileWatcher::StopWatching()
{
    if (handle_)
    {
        shouldRun_ = false;

        // Create and delete a dummy file to make sure the watcher loop terminates
        // This is only required on Windows platform
        // TODO: Remove this temp write approach as it depends on user write privilege
#ifdef _WIN32
        ea::string dummyFileName = path_ + "dummy.tmp";
        File file(context_, dummyFileName, FILE_WRITE);
        file.Close();
        if (fileSystem_)
            fileSystem_->Delete(dummyFileName);
#endif

#ifndef _WIN32
        // The thread uses the watcher, so it has to be stopped first before closing it
        Stop();
#endif

#ifdef _WIN32
        CloseHandle((HANDLE)dirHandle_);
#elif defined(__linux__)
        for (auto i = dirHandle_.begin(); i != dirHandle_.end(); ++i)
            inotify_rm_watch(watchHandle_, i->first);
        dirHandle_.clear();
#elif defined(__APPLE__) && !defined(IOS) && !defined(TVOS)
        CloseFileWatcher(watcher_);
#endif

#ifdef _WIN32
        Stop();
#endif

        URHO3D_LOGDEBUG("Stopped watching path " + path_);
        path_.clear();
    }
}

void FileWatcher::SetDelay(float interval)
{
    delay_ = Max(interval, 0.0f);
}

void FileWatcher::ThreadFunction()
{
#ifdef URHO3D_FILEWATCHER
    URHO3D_PROFILE_THREAD("FileWatcher Thread");

#ifdef _WIN32
    unsigned char buffer[BUFFERSIZE];
    DWORD bytesFilled = 0;

    while (shouldRun_)
    {
        if (ReadDirectoryChangesW((HANDLE)dirHandle_,
            buffer,
            BUFFERSIZE,
            watchSubDirs_,
            FILE_NOTIFY_CHANGE_FILE_NAME |
            FILE_NOTIFY_CHANGE_LAST_WRITE |
            FILE_NOTIFY_CHANGE_DIR_NAME,
            &bytesFilled,
            nullptr,
            nullptr))
        {
            // The changes did not fit into the buffer
            if (bytesFilled == 0)
                AddChange({FILECHANGE_MODIFIED, EMPTY_STRING, EMPTY_STRING});

            unsigned offset = 0;
            FileChange rename{FILECHANGE_RENAMED, EMPTY_STRING, EMPTY_STRING};

            while (offset < bytesFilled)
            {
                FILE_NOTIFY_INFORMATION* record = (FILE_NOTIFY_INFORMATION*)&buffer[offset];

                ea::string fileName;
                const wchar_t* src = record->FileName;
                const wchar_t* end = src + record->FileNameLength / 2;
                while (src < end)
                    AppendUTF8(fileName, DecodeUTF16(src));

                fileName = GetInternalPath(fileName);

                if (record->Action == FILE_ACTION_MODIFIED)
                    AddChange({ FILECHANGE_MODIFIED, fileName, EMPTY_STRING });
                else if (record->Action == FILE_ACTION_ADDED)
                    AddChange({ FILECHANGE_ADDED, fileName, EMPTY_STRING });
                else if (record->Action == FILE_ACTION_REMOVED)
                    AddChange({ FILECHANGE_REMOVED, fileName, EMPTY_STRING });
                else if (record->Action == FILE_ACTION_RENAMED_OLD_NAME)
                    rename.oldFileName_ = fileName;
                else if (record->Action == FILE_ACTION_RENAMED_NEW_NAME)
                    rename.fileName_ = fileName;

                if (!rename.oldFileName_.empty() && !rename.fileName_.empty())
                {
                    AddChange(rename);
                    rename = {FILECHANGE_RENAMED, EMPTY_STRING, EMPTY_STRING};
                }

                if (!record->NextEntryOffset)
                    break;
                else
                    offset += record->NextEntryOffset;
            }
        }
        else if (GetLastError() == ERROR_NOTIFY_ENUM_DIR)
            AddChange({FILECHANGE_MODIFIED, EMPTY_STRING, EMPTY_STRING});
    }
#elif defined(__linux__)
    unsigned char buffer[BUFFERSIZE];

    while (shouldRun_)
    {
        unsigned available = 0;
        ioctl(watchHandle_, FIONREAD, &available);

        if (available == 0)
        {
            Time::Sleep(100);
            continue;
        }

        int i = 0;
        auto length = (int)read(watchHandle_, buffer, Min(available, sizeof(buffer)));

        if (length < 0)
            return;

        ea::unordered_map<unsigned, FileChange> renames;
        while (i < length)
        {
            auto* event = (inotify_event*)&buffer[i];

            // Changes are lost, the new directories can miss their watches
            if (event->mask & IN_Q_OVERFLOW)
            {
                AddWatches(EMPTY_STRING);
                AddChange({FILECHANGE_MODIFIED, EMPTY_STRING, EMPTY_STRING});
            }

            if (event->len > 0)
            {
                ea::string fileName = dirHandle_[event->wd] + event->name;

                // Watch new directory. Report its files unless it is renamed within the watched tree.
                if (watchSubDirs_ && (event->mask & IN_ISDIR) && (event->mask & (IN_CREATE | IN_MOVED_TO)))
                {
                    const ea::string dirName = AddTrailingSlash(fileName);
                    if (AddWatches(dirName)
                        && ((event->mask & IN_CREATE) || renames[event->cookie].oldFileName_.empty()))
                    {
                        ea::vector<ea::string> files;
                        fileSystem_->ScanDir(files, path_ + dirName, "*", SCAN_FILES | SCAN_RECURSIVE);
                        for (const ea::string& file : files)
                            AddChange({FILECHANGE_ADDED, dirName + file, EMPTY_STRING});
                    }
                }

                if ((event->mask & IN_CREATE) == IN_CREATE)
                    AddChange({FILECHANGE_ADDED, fileName, EMPTY_STRING});
                else if ((event->mask & IN_DELETE) == IN_DELETE)
                    AddChange({FILECHANGE_REMOVED, fileName, EMPTY_STRING});
                else if ((event->mask & IN_MODIFY) == IN_MODIFY || (event->mask & IN_ATTRIB) == IN_ATTRIB)
                    AddChange({FILECHANGE_MODIFIED, fileName, EMPTY_STRING});
                else if (event->mask & IN_MOVE)
                {
                    auto& entry = renames[event->cookie];
                    if ((event->mask & IN_MOVED_FROM) == IN_MOVED_FROM)
                        entry.oldFileName_ = fileName;
                    else if ((event->mask & IN_MOVED_TO) == IN_MOVED_TO)
                        entry.fileName_ = fileName;

                    if (!entry.oldFileName_.empty() && !entry.fileName_.empty())
                    {
                        entry.kind_ = FILECHANGE_RENAMED;
                        AddChange(entry);
                    }
                }
            }

            i += sizeof(inotify_event) + event->len;
        }

        // A file moved in from outside has no source, a file moved outside has no target.
        // Later events of the batch can be older than the disk state, so compare with the disk.
        for (const auto& [cookie, change] : renames)
        {
            if (cookie == 0)
                continue;
            if (change.oldFileName_.empty() && !change.fileName_.empty()
                && fileSystem_->Exists(path_ + change.fileName_))
                AddChange({FILECHANGE_ADDED, change.fileName_, EMPTY_STRING});
            else if (change.fileName_.empty() && !change.oldFileName_.empty()
                && !fileSystem_->Exists(path_ + change.oldFileName_))
                AddChange({FILECHANGE_REMOVED, change.oldFileName_, EMPTY_STRING});
        }
    }
#elif defined(__APPLE__) && !defined(IOS) && !defined(TVOS)
    while (shouldRun_)
    {
        Time::Sleep(100);

        char* changesText = ReadFileWatcher(watcher_);
        const ea::string changes = changesText;
        free(changesText);
        if (!changes.empty())
        {
            ea::vector<ea::string> fileChanges = changes.split('\n');
            FileChange change{};
            for (const ea::string& fileResult : fileChanges)
            {
                change.kind_ = (FileChangeKind)(fileResult[0] - '0'); // First byte is change kind.
                ea::string fileName = &fileResult.at(1);
                if (change.kind_ == FILECHANGE_RENAMED)
                {
                    if (GetSubsystem<FileSystem>()->FileExists(fileName))
                        change.fileName_ = ea::move(fileName);
                    else
                        change.oldFileName_ = ea::move(fileName);

                    if (!change.fileName_.empty() && !change.oldFileName_.empty())
                    {
                        AddChange(change);
                        change = {};
                    }
                }
                else
                {
                    change.fileName_ = ea::move(fileName);
                    AddChange(change);
                    change = {};
                }
            }
        }
    }
#endif
#endif
}

void FileWatcher::AddChange(const FileChange& change)
{
    MutexLock lock(changesMutex_);

    auto it = changes_.find(change.fileName_);
    if (it == changes_.end())
        changes_[change.fileName_].change_ = change;
    else
    {
        // A modification does not change the pending kind.
        FileChange& pending = it->second.change_;
        if (change.kind_ != FILECHANGE_MODIFIED)
            pending.kind_ = change.kind_;

        ea::string lostFileName;
        if (!change.oldFileName_.empty())
        {
            if (pending.oldFileName_ != change.oldFileName_)
                lostFileName = pending.oldFileName_;
            pending.oldFileName_ = change.oldFileName_;
        }

        // Reset the timer associated with the filename. Will be notified once timer exceeds the delay
        it->second.timer_.Reset();

        // Report the removal of a previous source of the rename. The insert invalidates the iterator.
        if (!lostFileName.empty())
        {
            const auto lost = changes_.find(lostFileName);
            if (lost == changes_.end() || lost->second.change_.kind_ == FILECHANGE_MODIFIED)
                changes_[lostFileName].change_ = {FILECHANGE_REMOVED, lostFileName, EMPTY_STRING};
        }
    }
}

bool FileWatcher::GetNextChange(FileChange& dest)
{
    MutexLock lock(changesMutex_);

    auto delayMsec = (unsigned)(delay_ * 1000.0f);

    if (changes_.empty())
        return false;
    else
    {
        for (auto i = changes_.begin(); i != changes_.end(); ++i)
        {
            if (i->second.timer_.GetMSec(false) >= delayMsec)
            {
                dest = i->second.change_;
                changes_.erase(i);
                return true;
            }
        }

        return false;
    }
}

}
