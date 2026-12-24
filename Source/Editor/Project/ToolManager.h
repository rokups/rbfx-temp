// Copyright (c) 2017-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once

#include "../Core/SettingsManager.h"

#include <Urho3D/Core/Timer.h>

#include <future>

namespace Urho3D
{

class JSONFile;
class Project;

/// Manages third-party tools. Make it SettingsPage for simplicity.
class ToolManager : public SettingsPage
{
    URHO3D_OBJECT(ToolManager, SettingsPage);

public:
    explicit ToolManager(Context* context);
    ~ToolManager() override;

    void Update();
    /// Return whether the first check of all tools is done.
    bool IsReady() const { return blender_.scanned_ && fbx2gltf_.scanned_; }

    bool HasBlender() const { return blender_.found_; }
    ea::string GetBlender() const;
    bool HasFBX2glTF() const { return fbx2gltf_.found_; }
    ea::string GetFBX2glTF() const;

    /// Implement SettingsPage
    /// @{
    ea::string GetUniqueName() override { return "Editor.ExternalTools"; }
    bool IsSerializable() override { return true; }

    void SerializeInBlock(Archive& archive) override;
    void RenderSettings() override;
    /// @}

private:
    struct Tool
    {
        bool found_{};
        ea::string path_;

        /// Whether the result of a scan is known.
        bool scanned_{};
        /// Path that is checked by the current or last scan.
        ea::string scannedPath_;
        bool scanPending_{true};
        bool isPathEdited_{};
        /// The destructor waits for the end of the scan.
        std::future<bool> scanResult_;
    };

    void UpdateTool(Tool& tool, const ea::string& command, const ea::vector<ea::string>& arguments);
    void SerializeTool(Archive& archive, const ea::string& name, Tool& tool);
    void RenderTool(const char* id, Tool& tool, const ea::string& hint);

    Tool blender_;
    Tool fbx2gltf_;
};

}
