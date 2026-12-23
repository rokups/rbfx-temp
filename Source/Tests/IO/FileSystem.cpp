// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/IO/File.h>
#include <Urho3D/IO/FileSystem.h>
#include <Urho3D/IO/IOEvents.h>
#include <Urho3D/Scene/Node.h>

#include <filesystem>

TEST_CASE("ResolvePath handles /")
{
    // Leading / preservation
    CHECK(ResolvePath("/bla") == "/bla");

    // Single / preservation
    CHECK(ResolvePath("/") == "/");

    // Consecutive / replaced with a single /
    CHECK(ResolvePath("root///bla") == "root/bla");
}

TEST_CASE("ResolvePath handles ..")
{
    // Keep old behaviour for ../ at root position
    CHECK(ResolvePath("../bla") == "bla");

    // Eliminate parent path if it is root
    CHECK(ResolvePath("root/../bla") == "bla");

    // Eliminate parent path
    CHECK(ResolvePath("root/sub/../bla") == "root/bla");

    // Eliminate parent paths when consecutive ..
    CHECK(ResolvePath("root/sub/sub2/../../bla") == "root/bla");

    // Eliminate parent paths when consecutive ..
    CHECK(ResolvePath("root/sub/../../bla") == "bla");

    // Eliminate trailing ..
    CHECK(ResolvePath("root/bla/..") == "root");
}

TEST_CASE("ResolvePath handles .")
{
    // Keep old behaviour for ./ at root position
    CHECK(ResolvePath("./bla") == "bla");

    // Eliminate parent path if it is root
    CHECK(ResolvePath("root/./bla") == "root/bla");

    // Eliminate trailing dot
    CHECK(ResolvePath("bla/.") == "bla");
}

#ifndef _WIN32
TEST_CASE("RemoveDir does not follow symbolic links")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto fs = context->GetSubsystem<FileSystem>();
    const ea::string root = fs->GetTemporaryDir() + "rbfx-test-remove-dir/";
    fs->RemoveDir(root, true);
    fs->CreateDirsRecursive(root + "shared");
    fs->CreateDirsRecursive(root + "deleted");
    File(context, root + "shared/file.txt", FILE_WRITE).WriteString("data");
    std::filesystem::create_directory_symlink((root + "shared").c_str(), (root + "deleted/link").c_str());

    CHECK(fs->RemoveDir(root + "deleted", true));
    CHECK_FALSE(fs->DirExists(root + "deleted"));
    CHECK(fs->FileExists(root + "shared/file.txt"));

    fs->RemoveDir(root, true);
}
#endif

#ifndef _WIN32
TEST_CASE("Async commands keep their arguments and have unique IDs")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto fs = context->GetSubsystem<FileSystem>();

    const unsigned first = fs->SystemRunAsync("/bin/sh", {"-c", "exit 0"});
    const unsigned second = fs->SystemRunAsync("/bin/sh", {"-c", "exit 0"});
    CHECK(first != second);

    ea::vector<unsigned> finished;
    auto listener = MakeShared<Node>(context);
    listener->SubscribeToEvent(E_ASYNCEXECFINISHED, [&](VariantMap& eventData)
    {
        CHECK(eventData[AsyncExecFinished::P_EXITCODE].GetInt() == 0);
        finished.push_back(eventData[AsyncExecFinished::P_REQUESTID].GetUInt());
    });
    for (unsigned i = 0; i < 500 && finished.size() < 2; ++i)
    {
        Time::Sleep(10);
        Tests::RunFrame(context, 0.01f);
    }
    CHECK(finished.size() == 2);
}
#endif

#ifndef _WIN32
TEST_CASE("SystemRun does not spin while it waits for output")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto fs = context->GetSubsystem<FileSystem>();

    ea::string output;
    const std::clock_t start = std::clock();
    CHECK(fs->SystemRun("/bin/sh", {"-c", "sleep 1; echo text"}, output) == 0);
    CHECK(std::clock() - start < CLOCKS_PER_SEC / 2);
    CHECK(output == "text\n");
}

TEST_CASE("SystemRun and SystemCommand return the exit code of the program")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto fs = context->GetSubsystem<FileSystem>();

    CHECK(fs->SystemRun("/bin/sh", {"-c", "exit 1"}) == 1);
    CHECK(fs->SystemCommand("exit 1") == 1);
    CHECK(fs->SystemCommand("exit 1", true) == 1);
}

TEST_CASE("SystemRun reads output that is larger than the pipe")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto fs = context->GetSubsystem<FileSystem>();

    ea::string output;
    CHECK(fs->SystemRun("/bin/sh", {"-c", "sleep 0.1; head -c 4000000 /dev/zero | tr '\\0' x"}, output) == 0);
    CHECK(output.size() == 4000000);
}
#endif

TEST_CASE("CopyDir copies hidden files")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto fs = context->GetSubsystem<FileSystem>();
    const ea::string root = fs->GetTemporaryDir() + "rbfx-test-copydir/";
    fs->RemoveDir(root, true);
    fs->CreateDirsRecursive(root + "from/.folder");
    File(context, root + "from/.folder/.file", FILE_WRITE).WriteString("data");

    CHECK(fs->CopyDir(root + "from", root + "to"));
    CHECK(fs->FileExists(root + "to/.folder/.file"));

    fs->RemoveDir(root, true);
}

TEST_CASE("MatchFileName handles case and empty path")
{
    CHECK(MatchFileName("Dir/File.TXT", "Dir", ".TXT"));
    CHECK_FALSE(MatchFileName("Dir/File.TXT", "dir", ""));
    CHECK_FALSE(MatchFileName("Dir/File.TXT", "Dir", ".txt"));
    CHECK(MatchFileName("Dir/File.TXT", "dir", ".txt", true, false));

    CHECK(MatchFileName("Dir/File.TXT", "", ".TXT"));
    CHECK(MatchFileName("File.TXT", "", "", false));
    CHECK_FALSE(MatchFileName("Dir/File.TXT", "", "", false));
}

TEST_CASE("Copy of a file onto itself keeps the file")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto fs = context->GetSubsystem<FileSystem>();
    const ea::string fileName = fs->GetTemporaryDir() + "rbfx-test-self-copy.txt";
    // A small file can stay in the stream buffer and hide the defect
    const ea::string data(100000, 'a');
    File(context, fileName, FILE_WRITE).WriteString(data);

    CHECK(fs->Copy(fileName, fileName));
    CHECK(File(context, fileName, FILE_READ).ReadString() == data);

    fs->Delete(fileName);
}

TEST_CASE("RemoveDir removes hidden subfolders")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto fs = context->GetSubsystem<FileSystem>();
    const ea::string root = fs->GetTemporaryDir() + "rbfx-test-remove-hidden/";
    fs->CreateDirsRecursive(root + ".hidden");
    File(context, root + ".hidden/file.txt", FILE_WRITE).WriteString("data");

    CHECK(fs->RemoveDir(root, true));
    CHECK_FALSE(fs->DirExists(root));
}

#ifndef _WIN32
TEST_CASE("GetCurrentDir supports long paths")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto fs = context->GetSubsystem<FileSystem>();
    const ea::string root = fs->GetTemporaryDir() + "rbfx-test-long-cwd/";
    const ea::string longDir = root + ea::string(200, 'a') + "/" + ea::string(200, 'b') + "/";
    REQUIRE(fs->CreateDirsRecursive(longDir));

    const auto previousDir = std::filesystem::current_path();
    std::filesystem::current_path(longDir.c_str());
    const ea::string currentDir = fs->GetCurrentDir();
    std::filesystem::current_path(previousDir);

    CHECK(currentDir.ends_with(ea::string(200, 'b') + "/"));
    fs->RemoveDir(root, true);
}
#endif

#ifndef _WIN32
TEST_CASE("GetUserDocumentsDir accepts a missing or long HOME")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto fs = context->GetSubsystem<FileSystem>();
    const char* home = getenv("HOME");
    const ea::string previousHome = home ? home : "";

    const ea::string longHome = "/" + ea::string(1000, 'a');
    setenv("HOME", longHome.c_str(), 1);
    const ea::string longResult = fs->GetUserDocumentsDir();
    unsetenv("HOME");
    const ea::string missingResult = fs->GetUserDocumentsDir();
    setenv("HOME", previousHome.c_str(), 1);

    CHECK(longResult == longHome + "/");
    CHECK(missingResult.empty());
}
#endif
