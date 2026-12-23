// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "OcclusionCulling.h"

#include <Urho3D/Graphics/Camera.h>
#include <Urho3D/Graphics/Graphics.h>
#include <Urho3D/Graphics/Light.h>
#include <Urho3D/Graphics/Material.h>
#include <Urho3D/Graphics/Model.h>
#include <Urho3D/Graphics/Octree.h>
#include <Urho3D/Graphics/Renderer.h>
#include <Urho3D/Graphics/StaticModel.h>
#include <Urho3D/Graphics/Zone.h>
#include <Urho3D/Input/FreeFlyController.h>
#include <Urho3D/Math/RandomEngine.h>
#include <Urho3D/RenderPipeline/RenderPipeline.h>
#include <Urho3D/Resource/ResourceCache.h>
#include <Urho3D/Scene/Scene.h>
#include <Urho3D/UI/BorderImage.h>
#include <Urho3D/UI/Font.h>
#include <Urho3D/UI/Text.h>
#include <Urho3D/UI/UI.h>

#include <Urho3D/DebugNew.h>

namespace
{

const int CITY_SIZE = 60;
const float BLOCK_SIZE = 16.0f;

}

OcclusionCulling::OcclusionCulling(Context* context)
    : Sample(context)
{
}

void OcclusionCulling::Start()
{
    Sample::Start();

    CreateScene();
    CreateStatisticsText();
    SetupViewports();
    SetLogoVisible(false); // The logo covers the top view

    SetMouseMode(MM_RELATIVE);
    SetMouseVisible(false);
}

void OcclusionCulling::CreateScene()
{
    auto* cache = GetSubsystem<ResourceCache>();

    scene_ = new Scene(context_);
    scene_->CreateComponent<Octree>();

    auto* renderPipeline = scene_->CreateComponent<RenderPipeline>();
    RenderPipelineSettings settings = renderPipeline->GetSettings();
    settings.sceneProcessor_.occlusionBufferSize_ = 512;
    // The near buildings hide almost everything, so do not draw the distant ones to the occlusion buffer
    settings.sceneProcessor_.occluderSizeThreshold_ = 0.2f;
    renderPipeline->SetSettings(settings);

    auto* zone = scene_->CreateChild("Zone")->CreateComponent<Zone>();
    zone->SetBoundingBox(BoundingBox(-1000.0f, 1000.0f));
    zone->SetAmbientColor(Color(0.4f, 0.4f, 0.4f));
    zone->SetFogColor(Color(0.4f, 0.5f, 0.8f));
    zone->SetFogStart(300.0f);
    zone->SetFogEnd(1000.0f);

    Node* lightNode = scene_->CreateChild("DirectionalLight");
    lightNode->SetDirection(Vector3(0.6f, -1.0f, 0.8f));
    lightNode->CreateComponent<Light>()->SetLightType(LIGHT_DIRECTIONAL);

    Node* planeNode = scene_->CreateChild("Plane");
    planeNode->SetScale(2 * CITY_SIZE * BLOCK_SIZE);
    auto* plane = planeNode->CreateComponent<StaticModel>();
    plane->SetModel(cache->GetResource<Model>("Models/Plane.mdl"));
    auto groundMaterial = cache->GetResource<Material>("Materials/Constant/MattWhite.xml")->Clone();
    groundMaterial->SetShaderParameter("MatDiffColor", Color(0.5f, 0.5f, 0.5f));
    plane->SetMaterial(groundMaterial);

    numObjects_ = 1;

    auto* buildingModel = cache->GetResource<Model>("Models/Box.mdl");
    ea::vector<SharedPtr<Material>> buildingMaterials;
    for (const Color& color : {Color(0.85f, 0.8f, 0.7f), Color(0.75f, 0.5f, 0.4f), Color(0.6f, 0.7f, 0.8f), Color(0.8f, 0.7f, 0.45f)})
    {
        auto material = cache->GetResource<Material>("Materials/Constant/MattWhite.xml")->Clone();
        material->SetShaderParameter("MatDiffColor", color);
        buildingMaterials.push_back(material);
    }
    RandomEngine random(1);
    for (int z = 0; z < CITY_SIZE; ++z)
    {
        for (int x = 0; x < CITY_SIZE; ++x)
        {
            // Some lots are empty, so there is more to see than one street
            if (random.GetFloat(0.0f, 1.0f) < 0.3f)
                continue;

            const Vector3 size(random.GetFloat(9.0f, 13.0f), random.GetFloat(15.0f, 50.0f), random.GetFloat(9.0f, 13.0f));

            Node* node = scene_->CreateChild("Building");
            node->SetPosition(Vector3((x - CITY_SIZE / 2) * BLOCK_SIZE, size.y_ / 2, (z - CITY_SIZE / 2) * BLOCK_SIZE));
            node->SetScale(size);

            auto* building = node->CreateComponent<StaticModel>();
            building->SetModel(buildingModel);
            building->SetMaterial(buildingMaterials[random.GetUInt(buildingMaterials.size())]);
            building->SetOccluder(true);
            ++numObjects_;
        }
    }

    cameraNode_ = scene_->CreateChild("Camera");
    cameraNode_->CreateComponent<FreeFlyController>();
    cameraNode_->CreateComponent<Camera>()->SetFarClip(1500.0f);
    cameraNode_->SetPosition(Vector3(BLOCK_SIZE / 2, 5.0f, -CITY_SIZE / 4 * BLOCK_SIZE));
    cameraNode_->SetRotation(Quaternion(20.0f, Vector3::UP));

    topCameraNode_ = scene_->CreateChild("TopCamera");
    topCameraNode_->CreateComponent<Camera>()->SetFarClip(1500.0f);
}

void OcclusionCulling::CreateStatisticsText()
{
    auto* cache = GetSubsystem<ResourceCache>();

    statisticsText_ = GetUIRoot()->CreateChild<Text>();
    statisticsText_->SetFont(cache->GetResource<Font>("Fonts/Anonymous Pro.ttf"), 18);
    statisticsText_->SetTextAlignment(HA_CENTER);
    statisticsText_->SetHorizontalAlignment(HA_CENTER);
    statisticsText_->SetPosition(0, 20);
}

void OcclusionCulling::SetupViewports()
{
    auto* graphics = GetSubsystem<Graphics>();
    auto* mainCamera = cameraNode_->GetComponent<Camera>();

    SetNumViewports(2);
    SetViewport(0, new Viewport(context_, scene_, mainCamera));

    const int border = 10;
    const int size = graphics->GetHeight() / 2;
    const IntVector2 corner = graphics->GetSize() - IntVector2(border, border);
    auto topViewport = MakeShared<Viewport>(context_, scene_, topCameraNode_->GetComponent<Camera>(),
        IntRect(corner - IntVector2(size, size), corner));
    topViewport->SetCullCamera(mainCamera);
    SetViewport(1, topViewport);

    // The UI is drawn over the viewports, so the frame of the top view is four lines
    const IntRect rect = topViewport->GetRect();
    const int line = 2;
    for (const IntRect& side : {IntRect(rect.left_, rect.top_, rect.right_, rect.top_ + line),
             IntRect(rect.left_, rect.bottom_ - line, rect.right_, rect.bottom_),
             IntRect(rect.left_, rect.top_, rect.left_ + line, rect.bottom_),
             IntRect(rect.right_ - line, rect.top_, rect.right_, rect.bottom_)})
    {
        auto* image = GetUIRoot()->CreateChild<BorderImage>();
        image->SetPosition(side.Min());
        image->SetSize(side.Size());
    }
}

void OcclusionCulling::Update(float timeStep)
{
    // Look down at the city in front of the main camera
    const Vector3 position = cameraNode_->GetWorldPosition();
    const Vector3 forward = Quaternion(cameraNode_->GetWorldRotation().YawAngle(), Vector3::UP) * Vector3::FORWARD;
    topCameraNode_->SetPosition(position - forward * 60.0f + Vector3::UP * 200.0f);
    topCameraNode_->LookAt(position + forward * 80.0f);

    elapsedTime_ += timeStep;
    ++numFrames_;
    if (elapsedTime_ < 0.5f)
        return;

    const RenderPipelineStats& stats = GetSubsystem<Renderer>()->GetViewport(0)->GetRenderPipelineView()->GetStats();
    statisticsText_->SetText(Format("Use WASD keys and mouse/touch to move\nRendered: {} of {} objects\nFrame: {:.1f} ms",
        stats.numGeometries_, numObjects_, elapsedTime_ * 1000.0f / numFrames_));
    elapsedTime_ = 0.0f;
    numFrames_ = 0;
}
