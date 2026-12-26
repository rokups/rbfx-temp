// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "ClusteredLighting.h"

#include <Urho3D/Core/Timer.h>
#include <Urho3D/Graphics/Camera.h>
#include <Urho3D/Graphics/Light.h>
#include <Urho3D/Graphics/Material.h>
#include <Urho3D/Graphics/Model.h>
#include <Urho3D/Graphics/Octree.h>
#include <Urho3D/Graphics/ProjectedDecal.h>
#include <Urho3D/Graphics/StaticModel.h>
#include <Urho3D/Graphics/Technique.h>
#include <Urho3D/Graphics/Texture2D.h>
#include <Urho3D/Graphics/Viewport.h>
#include <Urho3D/Graphics/Zone.h>
#include <Urho3D/Input/FreeFlyController.h>
#include <Urho3D/RenderAPI/RenderDevice.h>
#include <Urho3D/RenderPipeline/RenderPipeline.h>
#include <Urho3D/UI/Font.h>
#include <Urho3D/UI/Text.h>

namespace
{

// Clustered lighting supports up to 255 lights in the view
const unsigned MAX_POINT_LIGHTS = 232;
const unsigned SPOT_GRID_SIZE = 4;
const unsigned NUM_SPOT_LIGHTS = SPOT_GRID_SIZE * SPOT_GRID_SIZE;
const float SCENE_SIZE = 70.0f;

const ea::pair<DirectLightingMode, const char*> LIGHTING_MODES[] = {
    {DirectLightingMode::ClusteredForward, "Clustered forward"},
    {DirectLightingMode::Forward, "Forward"},
    {DirectLightingMode::DeferredPBR, "Deferred"},
};

} // namespace

ClusteredLighting::ClusteredLighting(Context* context)
    : Sample(context)
    , numPointLights_(MAX_POINT_LIGHTS)
{
}

void ClusteredLighting::Start()
{
    Sample::Start();

    CreateScene();
    CreateDecals();
    CreateLights();
    UpdateLightingMode();
    UpdateLightFeatures();
    AnimateLights(0.0f);
    SetViewport(0, new Viewport(context_, scene_, cameraNode_->GetComponent<Camera>()));

    statusText_ = GetUIRoot()->CreateChild<Text>();
    statusText_->SetFont(GetSubsystem<ResourceCache>()->GetResource<Font>("Fonts/Anonymous Pro.ttf"), 15);
    statusText_->SetTextAlignment(HA_CENTER);
    statusText_->SetHorizontalAlignment(HA_CENTER);
    statusText_->SetPosition(0, 20);

    SetMouseMode(MM_RELATIVE);
    SetMouseVisible(false);
}

void ClusteredLighting::CreateScene()
{
    auto* cache = GetSubsystem<ResourceCache>();

    scene_ = new Scene(context_);
    scene_->CreateComponent<Octree>();
    scene_->CreateComponent<RenderPipeline>();

    auto* zone = scene_->CreateChild("Zone")->CreateComponent<Zone>();
    zone->SetBoundingBox(BoundingBox(-1000.0f, 1000.0f));
    zone->SetAmbientColor(Color(0.08f, 0.09f, 0.14f));
    zone->SetFogColor(Color(0.02f, 0.03f, 0.06f));
    zone->SetFogStart(40.0f);
    zone->SetFogEnd(110.0f);

    const auto createObject = [&](const char* model, const char* material, const Vector3& position, const Vector3& scale)
    {
        Node* node = scene_->CreateChild();
        node->SetPosition(position);
        node->SetScale(scale);
        auto* object = node->CreateComponent<StaticModel>();
        object->SetModel(cache->GetResource<Model>(model));
        object->SetMaterial(cache->GetResource<Material>(material));
        object->SetCastShadows(true);
        return node;
    };

    createObject("Models/Plane.mdl", "Materials/StoneTiled.xml", Vector3::ZERO, Vector3(100.0f, 1.0f, 100.0f));

    SetRandomSeed(1);
    const int gridSize = 10;
    for (int i = 0; i < gridSize * gridSize; ++i)
    {
        const Vector2 cell(static_cast<float>(i % gridSize), static_cast<float>(i / gridSize));
        const Vector2 position = (cell / (gridSize - 1.0f) - Vector2(0.5f, 0.5f)) * SCENE_SIZE;
        const float angle = Random(360.0f);
        if (i % 3 == 0)
        {
            createObject("Models/Cylinder.mdl", "Materials/Stone.xml", Vector3(position.x_, 2.0f, position.y_),
                Vector3(1.2f, 4.0f, 1.2f));
        }
        else
        {
            createObject("Models/Mushroom.mdl", "Materials/Mushroom.xml", Vector3(position.x_, 0.0f, position.y_),
                Vector3::ONE * Random(1.0f, 2.0f))
                ->SetRotation(Quaternion(angle, Vector3::UP));
        }
    }

    cameraNode_ = scene_->CreateChild("Camera");
    cameraNode_->CreateComponent<FreeFlyController>();
    cameraNode_->CreateComponent<Camera>()->SetFarClip(150.0f);
    cameraNode_->SetPosition(Vector3(0.0f, 12.0f, -42.0f));
    cameraNode_->SetRotation(Quaternion(22.0f, 0.0f, 0.0f));
}

void ClusteredLighting::CreateDecals()
{
    auto* cache = GetSubsystem<ResourceCache>();
    decalsNode_ = scene_->CreateChild("Decals");

    // Decals show only in clustered lighting
    const auto createDecal = [&](const char* texture, const Vector3& position, const Quaternion& rotation,
        const Vector3& scale)
    {
        Node* node = decalsNode_->CreateChild("Decal");
        node->SetTransform(position, rotation, scale);
        auto* decal = node->CreateComponent<ProjectedDecal>();
        decal->SetDiffuseTexture(cache->GetResource<Texture2D>(texture));
        return decal;
    };

    const auto createStripe = [&](const Vector3& position, const Quaternion& rotation, const Vector3& scale)
    {
        // An opaque texel of the image gives a plain color
        createDecal("Textures/UrhoDecalAlpha.dds", position, rotation, scale)
            ->SetUVRect(Rect(0.277f, 0.373f, 0.277f, 0.373f));
    };

    const float cellSize = SCENE_SIZE / 9.0f;
    const Quaternion down(90.0f, Vector3::RIGHT);
    for (int i = 0; i < 100; ++i)
    {
        const Vector3 position((i % 10) * cellSize - SCENE_SIZE / 2, 0.0f, (i / 10) * cellSize - SCENE_SIZE / 2);
        const Vector3 center = position + Vector3(0.5f * cellSize, 0.0f, 0.0f);
        const Vector3 crossing = center + Vector3(0.0f, 0.0f, 0.5f * cellSize);

        // The box contains the front half of the column
        if (i % 3 == 0)
            createStripe(position + Vector3(0.0f, 2.5f, -0.6f), Quaternion::IDENTITY, Vector3(1.6f, 0.5f, 1.4f));
        // Dashed line on the floor
        createStripe(center, down, Vector3(0.3f, 3.0f, 0.5f));

        if (i % 4 == 1)
            createDecal("Textures/LogoLarge.png", crossing, down, Vector3(5.0f, 2.5f, 0.5f));
        else if (i % 4 == 3)
        {
            createDecal("Textures/Decal/DecalMat.Diffuse.png", crossing, down, Vector3(2.0f, 2.0f, 0.5f))
                ->SetNormalTexture(cache->GetResource<Texture2D>("Textures/Decal/DecalMat.Normal.dds"));
        }
    }
}

void ClusteredLighting::CreateLights()
{
    auto* cache = GetSubsystem<ResourceCache>();

    // Lights of the same color share the material of the lamp
    const unsigned numColors = 8;
    SharedPtr<Material> lampMaterials[numColors];
    Color colors[numColors];
    for (unsigned i = 0; i < numColors; ++i)
    {
        colors[i].FromHSV(static_cast<float>(i) / numColors, 0.75f, 1.0f);
        lampMaterials[i] = MakeShared<Material>(context_);
        lampMaterials[i]->SetTechnique(0, cache->GetResource<Technique>("Techniques/NoTextureUnlit.xml"));
        lampMaterials[i]->SetShaderParameter("MatDiffColor", colors[i]);
    }

    for (unsigned i = 0; i < MAX_POINT_LIGHTS; ++i)
    {
        MovingLight& movingLight = pointLights_.emplace_back();
        movingLight.center_.x_ = Random(-0.5f, 0.5f) * SCENE_SIZE;
        movingLight.center_.y_ = Random(0.5f, 2.5f);
        movingLight.center_.z_ = Random(-0.5f, 0.5f) * SCENE_SIZE;
        movingLight.radius_ = Random(1.0f, 4.0f);
        movingLight.speed_ = Random(20.0f, 60.0f) * (i % 2 ? 1.0f : -1.0f);
        movingLight.phase_ = Random(360.0f);

        Node* node = scene_->CreateChild("PointLight");
        node->SetScale(0.2f);
        movingLight.node_ = node;

        auto* light = node->CreateComponent<Light>();
        light->SetLightType(LIGHT_POINT);
        light->SetColor(colors[i % numColors]);
        light->SetRange(5.0f);

        auto* lamp = node->CreateComponent<StaticModel>();
        lamp->SetModel(cache->GetResource<Model>("Models/Sphere.mdl"));
        lamp->SetMaterial(lampMaterials[i % numColors]);
    }

    for (unsigned i = 0; i < NUM_SPOT_LIGHTS; ++i)
    {
        const Vector2 cell(static_cast<float>(i % SPOT_GRID_SIZE), static_cast<float>(i / SPOT_GRID_SIZE));
        const Vector2 position = ((cell + Vector2(0.5f, 0.5f)) / SPOT_GRID_SIZE - Vector2(0.5f, 0.5f)) * SCENE_SIZE;
        Node* node = scene_->CreateChild("SpotLight");
        node->SetPosition(Vector3(position.x_, 12.0f, position.y_));
        spotLights_.emplace_back(node);

        auto* light = node->CreateComponent<Light>();
        light->SetLightType(LIGHT_SPOT);
        light->SetColor(Color(0.7f, 0.8f, 1.0f));
        light->SetBrightness(2.0f);
        light->SetRange(20.0f);
        light->SetFov(50.0f);
    }
}

void ClusteredLighting::UpdateLightingMode()
{
    auto* renderPipeline = scene_->GetComponent<RenderPipeline>();
    RenderPipelineSettings settings = renderPipeline->GetSettings();
    settings.sceneProcessor_.lightingMode_ = LIGHTING_MODES[lightingModeIndex_].first;
    // Forward lighting needs this limit for each object to show the same image
    settings.sceneProcessor_.maxPixelLights_ = MAX_POINT_LIGHTS + NUM_SPOT_LIGHTS;
    // Clustered lighting uses one page of the shadow atlas, so all shadow maps must fit in it
    settings.sceneProcessor_.spotShadowSize_ = 512;
    settings.shadowMapAllocator_.shadowAtlasPageSize_ = 2048;
    renderPipeline->SetSettings(settings);
}

void ClusteredLighting::UpdateLightFeatures()
{
    auto* cache = GetSubsystem<ResourceCache>();
    auto* ramp = texturesEnabled_ ? cache->GetResource<Texture2D>("Textures/RampExtreme.png") : nullptr;
    auto* shape = texturesEnabled_ ? cache->GetResource<Texture2D>("Textures/LogoLarge.png") : nullptr;

    for (unsigned i = 0; i < pointLights_.size(); ++i)
    {
        pointLights_[i].node_->SetEnabled(i < static_cast<unsigned>(numPointLights_));
        if (i % 4 == 0)
            pointLights_[i].node_->GetComponent<Light>()->SetRampTexture(ramp);
    }
    decalsNode_->SetDeepEnabled(decalsEnabled_);
    for (Node* node : spotLights_)
    {
        node->SetEnabled(spotLightsEnabled_);
        auto* light = node->GetComponent<Light>();
        light->SetCastShadows(shadowsEnabled_);
        light->SetShapeTexture(shape);
    }
}

void ClusteredLighting::AnimateLights(float timeStep)
{
    animationTime_ += timeStep;
    for (const MovingLight& light : pointLights_)
    {
        const float angle = light.phase_ + light.speed_ * animationTime_;
        light.node_->SetPosition(light.center_ + Vector3(Cos(angle), 0.0f, Sin(angle)) * light.radius_);
    }
    for (unsigned i = 0; i < spotLights_.size(); ++i)
    {
        const float phase = i * 90.0f;
        const float pitch = 75.0f + 10.0f * Sin(animationTime_ * 20.0f + phase);
        spotLights_[i]->SetRotation(Quaternion(pitch, animationTime_ * 15.0f + phase, 0.0f));
    }
}

void ClusteredLighting::Update(float timeStep)
{
    auto* input = GetSubsystem<Input>();

    if (input->GetKeyPress(KEY_L))
    {
        lightingModeIndex_ = (lightingModeIndex_ + 1) % ea::size(LIGHTING_MODES);
        UpdateLightingMode();
    }

    const ea::pair<Key, bool*> toggles[] = {
        {KEY_SPACE, &animate_},
        {KEY_P, &spotLightsEnabled_},
        {KEY_H, &shadowsEnabled_},
        {KEY_T, &texturesEnabled_},
        {KEY_C, &decalsEnabled_},
    };
    for (const auto& [key, value] : toggles)
    {
        if (input->GetKeyPress(key))
            *value = !*value;
    }

    const int change = static_cast<int>(input->GetKeyDown(KEY_X)) - static_cast<int>(input->GetKeyDown(KEY_Z));
    numPointLights_ = Clamp(numPointLights_ + change * 100.0f * timeStep, 0.0f, static_cast<float>(MAX_POINT_LIGHTS));

    UpdateLightFeatures();
    AnimateLights(animate_ ? timeStep : 0.0f);
    UpdateStatus();
}

void ClusteredLighting::UpdateStatus()
{
    const auto toString = [](bool value) { return value ? "on" : "off"; };
    const unsigned numLights = static_cast<unsigned>(numPointLights_) + (spotLightsEnabled_ ? NUM_SPOT_LIGHTS : 0);

    statusText_->SetText(Format("Use WASD/QE keys and mouse/touch to move\n"
        "L to change lighting mode: {}\n"
        "Z/X to change number of lights: {}\n"
        "Space to toggle movement: {}\n"
        "P to toggle spot lights: {}\n"
        "H to toggle shadows of spot lights: {}\n"
        "T to toggle light textures: {}\n"
        "C to toggle decals: {}\n"
        "{} draw calls, {} FPS",
        LIGHTING_MODES[lightingModeIndex_].second, numLights, toString(animate_), toString(spotLightsEnabled_),
        toString(shadowsEnabled_), toString(texturesEnabled_), toString(decalsEnabled_),
        GetSubsystem<RenderDevice>()->GetStats().numDraws_, RoundToInt(GetSubsystem<Time>()->GetFramesPerSecond())));
}
