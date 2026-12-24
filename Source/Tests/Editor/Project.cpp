// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.

#include "../CommonUtils.h"

#include <Editor/Core/EditorPluginManager.h>
#include <Editor/Foundation/ResourceBrowserTab.h>
#include <Editor/Project/AssetManager.h>
#include <Editor/Project/CloseDialog.h>
#include <Editor/Project/Project.h>
#include <Editor/Project/ResourceEditorTab.h>
#include <Editor/Project/ToolManager.h>

#include <Urho3D/Core/ProcessUtils.h>
#include <Urho3D/Core/Timer.h>
#include <Urho3D/IO/File.h>
#include <Urho3D/IO/FileSystem.h>
#include <Urho3D/Resource/JSONFile.h>
#include <Urho3D/SystemUI/SystemUI.h>
#include <Urho3D/Utility/AssetPipeline.h>
#include <Urho3D/Utility/AssetTransformer.h>

#include <IconFontCppHeaders/IconsFontAwesome6.h>

#ifndef _WIN32
    #include <sys/stat.h>
    #include <unistd.h>
#endif

namespace
{

/// Headless project in a temporary directory. The context is not shared, because the project replaces subsystems.
struct TestProject
{
    TestProject()
        : context_((Tests::ResetContext(), Tests::CreateCompleteContext()))
        , fs_(context_->GetSubsystem<FileSystem>())
        , directory_(context_, fs_->GetProgramDir() + "rbfx-test-" + GenerateUUID() + "/")
        , path_(directory_.GetPath())
    {
        context_->RegisterSubsystem<EditorPluginManager>();
    }

    ~TestProject() { Close(); }

    void Open(ProjectFlags flags = {})
    {
        project_ = MakeShared<Project>(context_, path_, path_ + "Settings.json", flags);
    }

    /// Render until the condition is true. The file watcher reports a change after one second.
    template <class T> bool RenderUntil(const T& condition)
    {
        for (unsigned i = 0; i < 100 && !condition(); ++i)
        {
            project_->Render();
            Time::Sleep(50);
        }
        return condition();
    }

    void Close()
    {
        if (!project_)
            return;
        project_->Destroy();
        project_ = nullptr;
        context_->RemoveSubsystem<Project>();
    }

    void Write(const ea::string& name, const ea::string& text)
    {
        fs_->CreateDirsRecursive(GetPath(path_ + name));
        File file(context_, path_ + name, FILE_WRITE);
        REQUIRE(file.Write(text.data(), text.size()) == text.size());
    }

    ea::string Read(const ea::string& name) { return File(context_, path_ + name).ReadText(); }

    SharedPtr<Context> context_;
    FileSystem* fs_;
    TemporaryDir directory_;
    ea::string path_;
    SharedPtr<Project> project_;
};

/// Transformer that fails while the flag is set.
class FailingTransformer : public AssetTransformer
{
    URHO3D_OBJECT(FailingTransformer, AssetTransformer);

public:
    using AssetTransformer::AssetTransformer;

    bool IsApplicable(const AssetTransformerInput& input) override { return input.resourceName_ == "Asset.txt"; }
    bool Execute(const AssetTransformerInput&, AssetTransformerOutput&, const AssetTransformerVector&) override
    {
        ++numCalls;
        return !fail;
    }

    static inline bool fail{};
    static inline unsigned numCalls{};
};

/// Transformer that records the processed assets.
class RecordingTransformer : public AssetTransformer
{
    URHO3D_OBJECT(RecordingTransformer, AssetTransformer);

public:
    using AssetTransformer::AssetTransformer;

    bool IsApplicable(const AssetTransformerInput& input) override { return input.resourceName_.ends_with(".src"); }
    bool Execute(
        const AssetTransformerInput& input, AssetTransformerOutput& output, const AssetTransformerVector&) override
    {
        names.push_back(input.resourceName_);
        AddDependency(input, output, input.originalInputFileName_ + ".txt2");
        return true;
    }

    static inline StringVector names;
};

SharedByteVector ToBytes(const ea::string& text)
{
    return ea::make_shared<ByteVector>(text.begin(), text.end());
}

} // namespace

TEST_CASE("Project keeps a failed save and repeats it")
{
    TestProject test;
    test.Open();
    test.Write("Data/Saved.txt", "old");
    test.fs_->CreateDir(test.path_ + "Data/Blocked.txt"); // A directory in the place of the file blocks the save

    test.project_->SaveFileDelayed(test.path_ + "Data/Saved.txt", "Saved.txt", ToBytes("new"));
    test.project_->SaveFileDelayed(test.path_ + "Data/Blocked.txt", "Blocked.txt", ToBytes("new"));
    test.project_->SaveResourcesOnly();

    CHECK(test.Read("Data/Saved.txt") == "new");
    CHECK_FALSE(test.project_->IsSaveFailed("Saved.txt"));
    CHECK(test.project_->IsSaveFailed("Blocked.txt"));
    CHECK_FALSE(test.fs_->FileExists(test.path_ + "Data/Blocked.txt.tmp"));

    test.fs_->RemoveDir(test.path_ + "Data/Blocked.txt", true);
    test.project_->SaveResourcesOnly();
    CHECK_FALSE(test.project_->IsSaveFailed("Blocked.txt"));
    CHECK(test.Read("Data/Blocked.txt") == "new");
}

TEST_CASE("Project does not close while a waiting save cannot finish")
{
    TestProject test;
    test.Open();
    test.fs_->CreateDirsRecursive(test.path_ + "Data/Blocked.txt");
    test.project_->SaveFileDelayed(test.path_ + "Data/Blocked.txt", "Blocked.txt", ToBytes("new"));
    CHECK(test.project_->CloseGracefully() != CloseProjectResult::Closed);

    // A new save of the same file does not clear the mark
    test.project_->SaveFileDelayed(test.path_ + "Data/Blocked.txt", "Blocked.txt", ToBytes("newer"));
    CHECK(test.project_->IsSaveFailed("Blocked.txt"));
}

#ifndef _WIN32
TEST_CASE("Project save keeps links, permissions and read-only files")
{
    TestProject test;
    test.Open();
    test.Write("Data/Real.txt", "old");
    test.Write("Data/ReadOnly.txt", "old");
    const ea::string realName = test.path_ + "Data/Real.txt";
    const ea::string linkName = test.path_ + "Data/Link.txt";
    const ea::string readOnlyName = test.path_ + "Data/ReadOnly.txt";
    REQUIRE(symlink(realName.c_str(), linkName.c_str()) == 0);
    chmod(realName.c_str(), 0640);
    chmod(readOnlyName.c_str(), 0444);

    test.project_->SaveFileDelayed(linkName, "Link.txt", ToBytes("new"));
    test.project_->SaveFileDelayed(readOnlyName, "ReadOnly.txt", ToBytes("new"));
    test.project_->SaveResourcesOnly();

    struct stat info{};
    CHECK((lstat(linkName.c_str(), &info) == 0 && S_ISLNK(info.st_mode)));
    CHECK((stat(realName.c_str(), &info) == 0 && (info.st_mode & 07777) == 0640));
    CHECK(test.Read("Data/Real.txt") == "new");
    if (geteuid() != 0)
        CHECK(test.Read("Data/ReadOnly.txt") == "old");
}
#endif

TEST_CASE("Project imports an asset again after a failed import")
{
    TestProject test;
    test.context_->AddFactoryReflection<FailingTransformer>();
    test.Write("Project.json", "{}");
    test.Write("Data/Asset.txt", "asset");
    AssetPipeline pipeline(test.context_);
    pipeline.AddTransformer(MakeShared<FailingTransformer>(test.context_));
    REQUIRE(pipeline.SaveFile(FileIdentifier{test.path_ + "Data/Default.assetpipeline"}));

    const auto runProject = [&](bool fail)
    {
        FailingTransformer::fail = fail;
        FailingTransformer::numCalls = 0;
        test.Open();
        REQUIRE(test.RenderUntil([&] { return test.project_->GetToolManager()->IsReady(); }));
        for (unsigned i = 0; i < 10; ++i)
            test.project_->Render();
        test.Close();
        return FailingTransformer::numCalls;
    };

    CHECK(runProject(true) == 1);
    CHECK(runProject(false) == 1);
    CHECK(runProject(false) == 0);
}

TEST_CASE("Project without Project.json keeps the existing data")
{
    TestProject test;
    test.Write("Data/Scenes/Default.scene", "user scene");
    test.Write("Data/Default.assetpipeline", "user pipeline");

    const auto flags = GENERATE(ProjectFlags{}, ProjectFlags{ProjectFlag::ReadOnly});
    test.Open(flags);
    test.Close();

    CHECK(test.Read("Data/Scenes/Default.scene") == "user scene");
    CHECK(test.Read("Data/Default.assetpipeline") == "user pipeline");
    CHECK(test.fs_->FileExists(test.path_ + "Project.json") == !flags.Test(ProjectFlag::ReadOnly));
}

#ifndef _WIN32
TEST_CASE("Project does not save over files that it cannot read")
{
    if (geteuid() == 0)
        return; // Root can read all files

    TestProject test;
    const ea::string fileName = test.path_ + "Settings.json";
    test.Write("Settings.json", "{\"Key\": 1}");
    chmod(fileName.c_str(), 0200);

    test.Open();
    test.Close();

    chmod(fileName.c_str(), 0600);
    CHECK(test.Read("Settings.json") == "{\"Key\": 1}");
}
#endif

TEST_CASE("Project does not save over damaged files")
{
    TestProject test;
    test.Write("Project.json", "<<<<<<< HEAD\n{}");
    test.Write("Settings.json", "{\"Settings\": ");

    test.Open();
    test.project_->Save();
    test.Close();

    CHECK(test.Read("Project.json") == "<<<<<<< HEAD\n{}");
    CHECK(test.Read("Settings.json") == "{\"Settings\": ");
}

TEST_CASE("Project keeps the settings of pages that are not registered")
{
    TestProject test;
    test.Write("Settings.json",
        R"({"Plugin.Page": {"Value": 7}, "Editor.ExternalTools": {"BlenderPath": "old"}})");

    test.Open();
    test.Close();

    JSONFile file(test.context_);
    REQUIRE(file.LoadFile(test.path_ + "Settings.json"));
    const JSONValue& settings = file.GetRoot();
    CHECK(settings.Get("Plugin.Page").Get("Value").GetInt() == 7);
    CHECK(settings.Get("Editor.ExternalTools").Get("BlenderPath").GetString() == "old");
}

TEST_CASE("Project keeps the transformers of a plugin that is not loaded")
{
    TestProject test;
    test.Write("Project.json", "{}");
    test.Write("Data/Default.assetpipeline",
        R"({"Transformers": [{"_Class": "PluginTransformer", "Value": 7}, {"_Class": "ModelImporter"}]})");

    test.Open();
    test.Close();

    const ea::string text = test.Read("Data/Default.assetpipeline");
    CHECK(text.contains("RetargetAnimationsTransformer")); // The update is done
    CHECK(text.contains("PluginTransformer"));
    CHECK(text.contains("\"Value\": 7"));
}

TEST_CASE("Project does not create a renamed or deleted file again")
{
    TestProject test;
    test.Open();
    const auto tab = MakeShared<ResourceBrowserTab>(test.context_);
    const ea::string dataPath = test.path_ + "Data/";
    test.Write("Data/Dir/File.txt", "old");

    test.project_->SaveFileDelayed(dataPath + "Dir/File.txt", "Dir/File.txt", ToBytes("new"));
    CHECK(tab->RenameOrMove(dataPath + "Dir", dataPath + "Moved", "Dir", "Moved", true));
    test.project_->SaveResourcesOnly();
    CHECK(test.Read("Data/Moved/File.txt") == "new");
    CHECK_FALSE(test.fs_->DirExists(dataPath + "Dir"));

    test.project_->SaveFileDelayed(dataPath + "Moved/File.txt", "Moved/File.txt", ToBytes("newer"));
    test.project_->SaveFileDelayed(dataPath + "Moved2/File.txt", "Moved2/File.txt", ToBytes("newer"));
    test.fs_->RemoveDir(dataPath + "Moved", true);
    test.project_->DiscardDelayedSavesInPath(dataPath + "Moved");
    test.project_->SaveResourcesOnly();
    CHECK_FALSE(test.fs_->DirExists(dataPath + "Moved"));
    CHECK(test.Read("Data/Moved2/File.txt") == "newer");
}

#ifdef URHO3D_FILEWATCHER
TEST_CASE("Project imports only new and changed assets while it is open")
{
    TestProject test;
    test.context_->AddFactoryReflection<RecordingTransformer>();
    test.Write("Project.json", "{}");
    test.Write("Data/Old.src", "old");
    test.Write("Data/Old.src.txt2", "old");
    test.Write("Data/Other.src", "old");
    AssetPipeline pipeline(test.context_);
    pipeline.AddTransformer(MakeShared<RecordingTransformer>(test.context_));
    REQUIRE(pipeline.SaveFile(FileIdentifier{test.path_ + "Data/Default.assetpipeline"}));

    auto& names = RecordingTransformer::names;
    names.clear();
    test.Open();
    REQUIRE(test.RenderUntil([&] { return names.size() >= 2; }));
    CHECK(names == StringVector{"Old.src", "Other.src"});

    // Files in new directories, ignored files and hidden files
    names.clear();
    test.project_->IgnoreFileNamePattern("*.ignored.src");
    test.Write("Data/New/.Hidden.src", "new");
    test.Write("Data/New/A.ignored.src", "new");
    test.Write("Data/New/Dir/New.src", "new");
    REQUIRE(test.RenderUntil([&] { return !names.empty(); }));
    CHECK(names == StringVector{"New/Dir/New.src"});

    // A changed file
    names.clear();
    REQUIRE(test.fs_->SetLastModifiedTime(test.path_ + "Data/Other.src", 1000));
    REQUIRE(test.RenderUntil([&] { return !names.empty(); }));
    CHECK(names == StringVector{"Other.src"});

    // A changed dependency. The name of another changed file is the start of its name.
    names.clear();
    test.Write("Data/Old.src.txt", "new");
    REQUIRE(test.fs_->SetLastModifiedTime(test.path_ + "Data/Old.src.txt2", 1000));
    Time::Sleep(1500); // Get both changes at the same time
    REQUIRE(test.RenderUntil([&] { return !names.empty(); }));
    CHECK(names == StringVector{"Old.src"});

    // A changed pipeline
    names.clear();
    REQUIRE(test.fs_->SetLastModifiedTime(test.path_ + "Data/Default.assetpipeline", 1000));
    REQUIRE(test.RenderUntil([&] { return names.size() >= 3; }));
    CHECK(names == StringVector{"New/Dir/New.src", "Old.src", "Other.src"});
}
#endif

#ifndef _WIN32
TEST_CASE("Project does not wait for the check of the external tools")
{
    TestProject test;
    test.Write("Project.json", "{}");
    test.Write("Tool.sh", "#!/bin/sh\nsleep 1\n");
    chmod((test.path_ + "Tool.sh").c_str(), 0700);
    test.Write("Settings.json",
        Format(R"({{"Editor.ExternalTools": {{"BlenderPath": "{}Tool.sh", "BlenderScanned": false}}}})", test.path_));

    test.Open();
    const ToolManager* toolManager = test.project_->GetToolManager();
    Timer timer;
    test.project_->Render();
    CHECK(timer.GetMSec(false) < 500);
    CHECK_FALSE(toolManager->IsReady());

    REQUIRE(test.RenderUntil([&] { return toolManager->IsReady(); }));
    CHECK(toolManager->HasBlender());
}
#endif

namespace
{

/// Tab that counts its open resources. The resources are unsaved until a save.
class TestResourceTab : public ResourceEditorTab
{
    URHO3D_OBJECT(TestResourceTab, ResourceEditorTab);

public:
    explicit TestResourceTab(Context* context)
        : ResourceEditorTab(context, "Test", "", EditorTabFlag::None, EditorTabPlacement::DockCenter)
    {
    }

    bool CanOpenResource(const ResourceFileDescriptor& desc) override { return false; }
    bool SupportMultipleResources() override { return supportMultiple_; }

    bool supportMultiple_{};

protected:
    void OnResourceLoaded(const ea::string& resourceName) override {}
    void OnResourceUnloaded(const ea::string& resourceName) override {}
    void OnActiveResourceChanged(const ea::string& oldName, const ea::string& newName) override {}
    void OnResourceSaved(const ea::string& resourceName) override {}
    void OnResourceShallowSaved(const ea::string& resourceName) override {}
};

class EmptyTestAction : public EditorAction
{
public:
    void Redo() const override {}
    void Undo() const override {}
};

} // namespace

TEST_CASE("Resource stays unsaved when its oldest actions leave the undo history")
{
    TestProject test;
    test.Open();
    UndoManager* undoManager = test.project_->GetUndoManager();
    const auto tab = MakeShared<TestResourceTab>(test.context_);
    tab->OpenResource("A");

    for (unsigned i = 0; i < 600; ++i)
    {
        undoManager->NewFrame();
        tab->PushAction(MakeShared<EmptyTestAction>());
    }
    CHECK(tab->IsResourceUnsaved("A"));

    // The first actions are not in the history, so the resource is still not in the saved state
    while (undoManager->Undo())
        ;
    CHECK(tab->IsResourceUnsaved("A"));

    tab->SaveResource("A");
    CHECK_FALSE(tab->IsResourceUnsaved("A"));
    while (undoManager->Redo())
        ;
    CHECK(tab->IsResourceUnsaved("A"));
}

TEST_CASE("Resource browser accepts an invalid root index")
{
    TestProject test;
    test.Open();
    const auto tab = MakeShared<ResourceBrowserTab>(test.context_);
    const unsigned lastRoot = tab->GetSelection().selectedRoot_;
    tab->ReadIniSettings("SelectedRoot=1000");
    CHECK(tab->GetSelection().selectedRoot_ == lastRoot);
    tab->ReadIniSettings("SelectedRoot=-1");
    CHECK(tab->GetSelection().selectedRoot_ == 0);
}

TEST_CASE("Project gives the context to the file analysis")
{
    TestProject test;
    test.Open();
    Context* context{};
    test.project_->AddAnalyzeFileCallback(
        [&](ResourceFileDescriptor&, const AnalyzeFileContext& ctx) { context = ctx.context_; });
    test.project_->GetResourceDescriptor("Test.txt");
    CHECK(context == test.context_);
}

TEST_CASE("Project imports an asset again after a close during the import")
{
    TestProject test;
    test.context_->AddFactoryReflection<FailingTransformer>();
    FailingTransformer::fail = false;
    FailingTransformer::numCalls = 0;
    test.Write("Project.json", "{}");
    test.Write("Data/Asset.txt", "asset");
    AssetPipeline pipeline(test.context_);
    pipeline.AddTransformer(MakeShared<FailingTransformer>(test.context_));
    REQUIRE(pipeline.SaveFile(FileIdentifier{test.path_ + "Data/Default.assetpipeline"}));

    test.Open();
    bool started = false;
    test.project_->GetAssetManager()->SetProcessCallback(
        [&](const AssetTransformerInputVector&, const AssetManager::OnProcessAssetCompleted&) { started = true; });
    REQUIRE(test.RenderUntil([&] { return started; }));
    CHECK(test.project_->GetAssetManager()->IsProcessing());
    test.Close();
    CHECK(FailingTransformer::numCalls == 0);

    test.Open();
    CHECK(test.RenderUntil([&] { return FailingTransformer::numCalls == 1; }));
}

namespace
{

/// User interface without a window for one dialog.
struct TestDialogUI
{
    TestDialogUI()
        : oldContext_(ui::GetCurrentContext())
        , context_(ui::CreateContext())
    {
        ui::SetCurrentContext(context_);
        ImGuiIO& io = ui::GetIO();
        io.IniFilename = nullptr;
        io.DisplaySize = ImVec2{800.0f, 600.0f};
        unsigned char* pixels{};
        int width{};
        int height{};
        io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
    }

    ~TestDialogUI()
    {
        ui::DestroyContext(context_);
        ui::SetCurrentContext(oldContext_);
    }

    void Render(CloseDialog& dialog)
    {
        ui::NewFrame();
        dialog.Render();
        saveSize_ = ui::CalcTextSize(saveLabel.c_str()).x;
        discardSize_ = ui::CalcTextSize(discardLabel.c_str()).x;
        ui::EndFrame();
    }

    /// Click a button in the last row: save, discard or cancel.
    void Click(CloseDialog& dialog, unsigned button)
    {
        // The size of the window is known after some frames
        for (unsigned i = 0; i < 3; ++i)
            Render(dialog);

        const ImGuiWindow* window = ui::FindWindowByName("Close?");
        REQUIRE(window);
        const ImGuiStyle& style = ui::GetStyle();
        const float padding = style.FramePadding.x * 2.0f + style.ItemSpacing.x;
        const float offsets[]{0.0f, saveSize_ + padding, saveSize_ + discardSize_ + padding * 2.0f};
        const float x = window->Pos.x + style.WindowPadding.x + 5.0f + offsets[button];

        ImGuiIO& io = ui::GetIO();
        io.AddMousePosEvent(x, window->Pos.y + window->Size.y - style.WindowPadding.y - 5.0f);
        Render(dialog);
        io.AddMouseButtonEvent(0, true);
        Render(dialog);
        io.AddMouseButtonEvent(0, false);
        Render(dialog);
    }

    static inline const ea::string saveLabel{ICON_FA_FLOPPY_DISK " Save & Close"};
    static inline const ea::string discardLabel{ICON_FA_TRIANGLE_EXCLAMATION " Discard & Close"};
    float saveSize_{};
    float discardSize_{};
    ImGuiContext* oldContext_{};
    ImGuiContext* context_{};
};

} // namespace

TEST_CASE("Close dialog runs only the callbacks of the selected button")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto dialog = MakeShared<CloseDialog>(context);
    TestDialogUI testUI;

    StringVector events;
    const auto request = [&](const ea::string& name)
    {
        CloseResourceRequest result;
        result.resourceNames_ = {name};
        result.onSave_ = [&events, name] { events.push_back("save " + name); };
        result.onDiscard_ = [&events, name] { events.push_back("discard " + name); };
        result.onCancel_ = [&events, name] { events.push_back("cancel " + name); };
        return result;
    };
    dialog->RequestClose(request("A"));
    dialog->RequestClose(request("B"));

    SECTION("Save")
    {
        testUI.Click(*dialog, 0);
        CHECK(events == StringVector{"save A", "save B"});
    }
    SECTION("Discard")
    {
        testUI.Click(*dialog, 1);
        CHECK(events == StringVector{"discard A", "discard B"});
    }
    SECTION("Cancel")
    {
        testUI.Click(*dialog, 2);
        CHECK(events == StringVector{"cancel A", "cancel B"});
    }
    SECTION("Save is disabled")
    {
        dialog->SetSaveEnabled(false);
        testUI.Click(*dialog, 0);
        CHECK(events.empty());
        CHECK(dialog->IsActive());
        return;
    }
    SECTION("Callback adds a request")
    {
        CloseResourceRequest last = request("C");
        last.onSave_ = [&] { dialog->RequestClose(request("D")); };
        dialog->RequestClose(last);

        testUI.Click(*dialog, 0);
        CHECK(events == StringVector{"save A", "save B"});
        CHECK(dialog->IsActive());

        events.clear();
        testUI.Click(*dialog, 1);
        CHECK(events == StringVector{"discard D"});
    }
    CHECK_FALSE(dialog->IsActive());
}
