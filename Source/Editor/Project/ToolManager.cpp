// Copyright (c) 2017-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../Project/ToolManager.h"

#include <Urho3D/Core/CoreEvents.h>
#include <Urho3D/IO/ArchiveSerialization.h>
#include <Urho3D/IO/FileSystem.h>
#include <Urho3D/SystemUI/SystemUI.h>
#include <Urho3D/SystemUI/Widgets.h>

#include <IconFontCppHeaders/IconsFontAwesome6.h>

namespace Urho3D
{

namespace
{

static const ea::string blenderDownloadUrl = "https://www.blender.org/download/";
static const ea::string fbx2gltfDownloadUrl = "https://github.com/godotengine/FBX2glTF/releases";

}

ToolManager::ToolManager(Context* context)
    : SettingsPage(context)
{
    SubscribeToEvent(E_UPDATE, &ToolManager::Update);
}

ToolManager::~ToolManager()
{
}

ea::string ToolManager::GetBlender() const
{
    return blender_.path_.empty() ? "blender" : blender_.path_;
}

ea::string ToolManager::GetFBX2glTF() const
{
    return fbx2gltf_.path_.empty() ? "FBX2glTF" : fbx2gltf_.path_;
}

void ToolManager::SerializeInBlock(Archive& archive)
{
    SerializeTool(archive, "Blender", blender_);
    SerializeTool(archive, "FBX2glTF", fbx2gltf_);
}

void ToolManager::SerializeTool(Archive& archive, const ea::string& name, Tool& tool)
{
    SerializeOptionalValue(archive, (name + "Found").c_str(), tool.found_);
    SerializeOptionalValue(archive, (name + "Path").c_str(), tool.path_);
    // Old files do not have this value, their result is always known. The result of an old path or of a running check is not.
    bool scanned = tool.scanned_ && !tool.scanPending_ && !tool.scanResult_.valid() && tool.path_ == tool.scannedPath_;
    SerializeOptionalValue(archive, (name + "Scanned").c_str(), scanned, true);

    if (archive.IsInput())
    {
        tool.scanned_ = scanned;
        tool.scannedPath_ = tool.path_;
        tool.scanPending_ = !tool.scanned_;
    }
}

void ToolManager::RenderSettings()
{
    ui::Text("Path to Blender executable (use system PATH if empty):");
    RenderTool("##BlenderPath", blender_, blenderDownloadUrl);

    ui::Separator();

    ui::Text("Path to FBX2glTF executable (use system PATH if empty):");
    RenderTool("##FBX2glTFPath", fbx2gltf_, fbx2gltfDownloadUrl);

    ui::Separator();

    if (ui::Button(ICON_FA_ARROWS_ROTATE " Refresh All"))
    {
        blender_.scanPending_ = true;
        fbx2gltf_.scanPending_ = true;
    }
}

void ToolManager::RenderTool(const char* id, Tool& tool, const ea::string& hint)
{
    if (tool.scanResult_.valid() || tool.scanPending_ || tool.path_ != tool.scannedPath_)
        ui::Text(ICON_FA_HOURGLASS " Tool is not checked yet");
    else if (tool.found_)
    {
        const ColorScopeGuard guard{ImGuiCol_Text, ImVec4{0.0f, 1.0f, 0.0f, 1.0f}};
        ui::Text(ICON_FA_SQUARE_CHECK " Tool is found and available");
    }
    else
    {
        {
            const ColorScopeGuard guard{ImGuiCol_Text, ImVec4{1.0f, 0.0f, 0.0f, 1.0f}};
            if (!tool.path_.empty())
                ui::Text(ICON_FA_TRIANGLE_EXCLAMATION " Tool is not found by the path '%s'", tool.path_.c_str());
            else
                ui::Text(ICON_FA_TRIANGLE_EXCLAMATION " Tool is not found in system PATH");
        }

        Widgets::TextURL("Download 3rdParty tool...", hint);
    }

    ui::InputText(id, &tool.path_);
    tool.isPathEdited_ = ui::IsItemActive();
}

void ToolManager::Update()
{
    UpdateTool(blender_, GetBlender(), {"-b", "-noaudio", "--python-expr", "import bpy; bpy.ops.wm.quit_blender()"});
    UpdateTool(fbx2gltf_, GetFBX2glTF(), {"-h"});
}

void ToolManager::UpdateTool(Tool& tool, const ea::string& command, const ea::vector<ea::string>& arguments)
{
    if (tool.scanResult_.valid())
    {
        if (tool.scanResult_.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            return;

        tool.found_ = tool.scanResult_.get();
        tool.scanned_ = true;
    }

    // Do not run a path that the user still types. The page sets the flag again in each frame.
    const bool isPathEdited = ea::exchange(tool.isPathEdited_, false);
    if (isPathEdited || (!tool.scanPending_ && tool.path_ == tool.scannedPath_))
        return;

    tool.scanPending_ = false;
    tool.scannedPath_ = tool.path_;

    const auto runTool = [=, fs = GetSubsystem<FileSystem>()]
    {
        ea::string output;
        return fs->SystemRun(command, arguments, output) >= 0;
    };
#ifdef URHO3D_THREADING
    tool.scanResult_ = std::async(std::launch::async, runTool);
#else
    tool.found_ = runTool();
    tool.scanned_ = true;
#endif
}

}
