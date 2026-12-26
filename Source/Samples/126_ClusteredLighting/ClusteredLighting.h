// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once

#include "Sample.h"

namespace Urho3D
{

class Text;

}

/// Huge light count example.
/// This sample demonstrates:
///     - Enabling of clustered forward lighting, which draws all lights in one pass
///     - Comparison with forward and deferred lighting
///     - Cost of each light feature: movement, spot lights, shadows, light textures
///     - Projected decals on the floor and on the columns
class ClusteredLighting : public Sample
{
    URHO3D_OBJECT(ClusteredLighting, Sample);

public:
    explicit ClusteredLighting(Context* context);

    void Start() override;

protected:
    /// Return XML patch instructions for screen joystick layout for a specific sample app, if any.
    ea::string GetScreenJoystickPatchString() const override { return
        "<patch>"
        "    <remove sel=\"/element/element[./attribute[@name='Name' and @value='Button0']]/attribute[@name='Is Visible']\" />"
        "    <replace sel=\"/element/element[./attribute[@name='Name' and @value='Button0']]/element[./attribute[@name='Name' and @value='Label']]/attribute[@name='Text']/@value\">Lighting</replace>"
        "    <add sel=\"/element/element[./attribute[@name='Name' and @value='Button0']]\">"
        "        <element type=\"Text\">"
        "            <attribute name=\"Name\" value=\"KeyBinding\" />"
        "            <attribute name=\"Text\" value=\"L\" />"
        "        </element>"
        "    </add>"
        "    <remove sel=\"/element/element[./attribute[@name='Name' and @value='Button1']]/attribute[@name='Is Visible']\" />"
        "    <replace sel=\"/element/element[./attribute[@name='Name' and @value='Button1']]/element[./attribute[@name='Name' and @value='Label']]/attribute[@name='Text']/@value\">Animation</replace>"
        "    <add sel=\"/element/element[./attribute[@name='Name' and @value='Button1']]\">"
        "        <element type=\"Text\">"
        "            <attribute name=\"Name\" value=\"KeyBinding\" />"
        "            <attribute name=\"Text\" value=\"SPACE\" />"
        "        </element>"
        "    </add>"
        "</patch>";
    }

private:
    void CreateScene();
    void CreateDecals();
    void CreateLights();
    void UpdateLightingMode();
    void UpdateLightFeatures();
    void AnimateLights(float timeStep);
    void UpdateStatus();
    void Update(float timeStep) override;

    struct MovingLight
    {
        SharedPtr<Node> node_;
        Vector3 center_;
        float radius_{};
        float speed_{};
        float phase_{};
    };

    ea::vector<MovingLight> pointLights_;
    ea::vector<SharedPtr<Node>> spotLights_;
    SharedPtr<Node> decalsNode_;
    SharedPtr<Text> statusText_;
    unsigned lightingModeIndex_{};
    float numPointLights_{};
    float animationTime_{};
    bool animate_{true};
    bool spotLightsEnabled_{true};
    bool shadowsEnabled_{true};
    bool texturesEnabled_{true};
    bool decalsEnabled_{true};
};
