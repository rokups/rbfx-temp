// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "GodRays.h"

#include <Urho3D/Core/Context.h>
#include <Urho3D/Graphics/Camera.h>
#include <Urho3D/Graphics/Light.h>
#include <Urho3D/Graphics/Material.h>
#include <Urho3D/Graphics/Model.h>
#include <Urho3D/Graphics/Octree.h>
#include <Urho3D/Graphics/Skybox.h>
#include <Urho3D/Graphics/StaticModel.h>
#include <Urho3D/Graphics/StaticModelGroup.h>
#include <Urho3D/Graphics/Technique.h>
#include <Urho3D/Graphics/Texture2D.h>
#include <Urho3D/Graphics/TextureCube.h>
#include <Urho3D/Graphics/Zone.h>
#include <Urho3D/Input/FreeFlyController.h>
#include <Urho3D/Input/Input.h>
#include <Urho3D/Math/RandomEngine.h>
#include <Urho3D/RenderPipeline/RenderBufferManager.h>
#include <Urho3D/RenderPipeline/RenderPath.h>
#include <Urho3D/RenderPipeline/RenderPipeline.h>
#include <Urho3D/RenderPipeline/ShaderConsts.h>
#include <Urho3D/RenderPipeline/SharedRenderPassState.h>
#include <Urho3D/Resource/ResourceCache.h>
#include <Urho3D/Scene/Scene.h>
#include <Urho3D/UI/Font.h>
#include <Urho3D/UI/Text.h>

#include <Urho3D/DebugNew.h>

namespace
{

const ea::string PASS_NAME{"Postprocess: God Rays"};
const ea::string DIRECTION_NAME{"God Rays: Light Direction"};
const ea::string COLOR_NAME{"God Rays: Color"};

}

GodRaysPass::GodRaysPass(Context* context)
    : RenderPass(context)
{
    attributes_.passName_ = PASS_NAME;
}

void GodRaysPass::RegisterObject(Context* context)
{
    context->AddFactoryReflection<GodRaysPass>(Category_RenderPass);

    URHO3D_COPY_BASE_ATTRIBUTES(RenderPass);
    URHO3D_UPDATE_ATTRIBUTE_DEFAULT_VALUE("Pass Name", PASS_NAME);
}

void GodRaysPass::CollectParameters(StringVariantMap& params) const
{
    DeclareParameter(DIRECTION_NAME, Vector3::DOWN, params);
    DeclareParameter(COLOR_NAME, Color::WHITE, params);
}

void GodRaysPass::UpdateParameters(const RenderPipelineSettings& settings, const StringVariantMap& params)
{
    lightDirection_ = LoadParameter(DIRECTION_NAME, params).GetVector3();
    color_ = LoadParameter(COLOR_NAME, params).GetColor();
}

void GodRaysPass::Update(const SharedRenderPassState& sharedState)
{
    if (buffers_[0])
        return;

    const RenderBufferParams params{TextureFormat::TEX_FORMAT_R16_FLOAT, 1, RenderBufferFlag::BilinearFiltering};
    for (SharedPtr<RenderBuffer>& buffer : buffers_)
        buffer = sharedState.renderBufferManager_->CreateColorBuffer(params, Vector2::ONE / 4.0f);
}

void GodRaysPass::Render(const SharedRenderPassState& sharedState)
{
    Camera* camera = sharedState.renderCamera_;
    RenderBufferManager* bufferManager = sharedState.renderBufferManager_;
    RawTexture* depthTexture = bufferManager->GetDepthStencilTexture();
    if (!camera || !depthTexture)
        return;

    // Fade out before the sun goes behind the camera, its position on the screen is not valid there
    const Vector3 toSun = -lightDirection_;
    const float intensity = SmoothStep(0.0f, 0.5f, camera->GetNode()->GetWorldDirection().DotProduct(toSun));
    if (intensity <= 0.0f)
        return;

    if (!pipelineStates_)
    {
        static const NamedSamplerStateDesc depthSamplers[] = {
            {ShaderResources::DepthBuffer, SamplerStateDesc::Nearest()}};
        static const NamedSamplerStateDesc colorSamplers[] = {{ShaderResources::Albedo, SamplerStateDesc::Bilinear()}};
        pipelineStates_ = PipelineStateCache{
            bufferManager->CreateQuadPipelineState(BLEND_REPLACE, "v2/P_GodRays", "MASK", depthSamplers),
            bufferManager->CreateQuadPipelineState(BLEND_REPLACE, "v2/P_GodRays", "BLUR", colorSamplers),
            bufferManager->CreateQuadPipelineState(BLEND_ADD, "v2/P_GodRays", "COMBINE", colorSamplers),
        };
    }

    const Vector2 sunPosition =
        camera->WorldToScreenPoint(camera->GetNode()->GetWorldPosition() + toSun * camera->GetFarClip());
    const Color color = sharedState.renderPipelineInterface_->IsLinearColorSpace() ? color_.GammaToLinear() : color_;

    const auto drawQuad = [&](ea::string_view comment, StaticPipelineStateId pipelineState, StringHash textureName,
                              RawTexture* texture, float rayStep)
    {
        const ShaderResourceDesc resources[] = {{textureName, texture}};
        const ShaderParameterDesc parameters[] = {
            {"SunParams",
                Vector4(sunPosition.x_ * 2.0f - 1.0f, 1.0f - sunPosition.y_ * 2.0f, camera->GetAspectRatio(), 0.07f)},
            {"RayColor", color.ToVector3() * intensity},
            {"RayStep", rayStep},
        };
        bufferManager->DrawViewportQuad(comment, pipelineState, resources, parameters);
    };

    bufferManager->SetRenderTargets(nullptr, {buffers_[0]});
    drawQuad("Find sky around the sun", pipelineStates_->mask_, ShaderResources::DepthBuffer, depthTexture, 0.0f);

    // Each blur spreads the 8 samples of the previous one, so 3 x 8 samples do the work of 8 x 8 x 8
    unsigned source = 0;
    for (const float rayStep : {1.0f / 128.0f, 1.0f / 16.0f, 1.0f / 2.0f})
    {
        bufferManager->SetRenderTargets(nullptr, {buffers_[1 - source]});
        drawQuad("Blur away from the sun", pipelineStates_->blur_, ShaderResources::Albedo,
            buffers_[source]->GetTexture(), rayStep);
        source = 1 - source;
    }

    bufferManager->SetOutputRenderTargets();
    drawQuad("Add god rays", pipelineStates_->combine_, ShaderResources::Albedo, buffers_[source]->GetTexture(), 0.0f);
}

GodRays::GodRays(Context* context)
    : Sample(context)
{
    if (!context->IsReflected<GodRaysPass>())
        GodRaysPass::RegisterObject(context);
}

void GodRays::Start()
{
    Sample::Start();

    CreateScene();
    SetupRenderPipeline();
    SetViewport(0, new Viewport(context_, scene_, cameraNode_->GetComponent<Camera>()));

    auto* text = GetUIRoot()->CreateChild<Text>();
    text->SetText("Use WASD/QE keys and mouse/touch to move\nZ/X to move the sun, R to toggle the rays");
    text->SetFont(GetSubsystem<ResourceCache>()->GetResource<Font>("Fonts/Anonymous Pro.ttf"), 15);
    text->SetTextAlignment(HA_CENTER);
    text->SetHorizontalAlignment(HA_CENTER);
    text->SetPosition(0, 20);

    SetMouseMode(MM_RELATIVE);
    SetMouseVisible(false);
}

void GodRays::CreateScene()
{
    auto* cache = GetSubsystem<ResourceCache>();

    scene_ = new Scene(context_);
    scene_->CreateComponent<Octree>();

    auto* zone = scene_->CreateChild("Zone")->CreateComponent<Zone>();
    zone->SetBoundingBox(BoundingBox(-1000.0f, 1000.0f));
    zone->SetAmbientColor(Color(0.1f, 0.1f, 0.15f));
    zone->SetBackgroundBrightness(1.2f);
    zone->SetZoneTexture(cache->GetResource<TextureCube>("Textures/Skybox.xml"));
    zone->SetFogColor(Color(0.65f, 0.55f, 0.5f));
    zone->SetFogStart(40.0f);
    zone->SetFogEnd(250.0f);

    auto skyMaterial = cache->GetResource<Material>("Materials/Skybox.xml")->Clone();
    skyMaterial->SetShaderParameter("MatDiffColor", Color(0.85f, 0.72f, 0.68f));
    auto* skybox = scene_->CreateChild("Sky")->CreateComponent<Skybox>();
    skybox->SetModel(cache->GetResource<Model>("Models/Box.mdl"));
    skybox->SetMaterial(skyMaterial);

    lightNode_ = scene_->CreateChild("Sun");
    lightNode_->SetRotation(Quaternion(14.0f, 186.0f, 0.0f));
    auto* light = lightNode_->CreateComponent<Light>();
    light->SetLightType(LIGHT_DIRECTIONAL);
    light->SetColor(Color(1.0f, 0.8f, 0.55f));
    light->SetBrightness(3.0f);
    light->SetCastShadows(true);
    light->SetShadowBias(BiasParameters(0.00025f, 0.5f));
    light->SetShadowCascade(CascadeParameters(10.0f, 30.0f, 80.0f, 200.0f, 0.8f));

    const auto createMaterial = [&](const char* texture, const Color& color, float tiling)
    {
        auto material = cache->GetResource<Material>("Materials/Constant/MattWhite.xml")->Clone();
        material->SetTechnique(0, cache->GetResource<Technique>("Techniques/Diff.xml"));
        material->SetTexture(ShaderResources::Albedo, cache->GetResource<Texture2D>(texture));
        material->SetShaderParameter("MatDiffColor", color);
        material->SetUVTransform(Vector2::ZERO, 0.0f, tiling);
        return material;
    };
    const auto groundMaterial = createMaterial("Textures/TerrainDetail1.dds", Color(0.9f, 1.0f, 0.7f), 100.0f);
    const auto trunkMaterial = createMaterial("Textures/TerrainDetail2.dds", Color(0.6f, 0.4f, 0.3f), 1.0f);
    const SharedPtr<Material> leavesMaterials[] = {
        createMaterial("Textures/TerrainDetail1.dds", Color(0.45f, 0.75f, 0.4f), 3.0f),
        createMaterial("Textures/TerrainDetail1.dds", Color(0.55f, 0.8f, 0.35f), 3.0f),
        createMaterial("Textures/TerrainDetail1.dds", Color(0.35f, 0.65f, 0.45f), 3.0f),
    };

    Node* groundNode = scene_->CreateChild("Ground");
    groundNode->SetScale(Vector3(500.0f, 1.0f, 500.0f));
    auto* ground = groundNode->CreateComponent<StaticModel>();
    ground->SetModel(cache->GetResource<Model>("Models/Plane.mdl"));
    ground->SetMaterial(groundMaterial);

    // The forest has thousands of parts, groups are much cheaper than separate objects.
    // Each block of 3x3 trees has its own groups, so blocks that are not visible are not drawn.
    const auto createGroup = [&](const char* model, Material* material)
    {
        auto* group = scene_->CreateChild("Group")->CreateComponent<StaticModelGroup>();
        group->SetModel(cache->GetResource<Model>(model));
        group->SetMaterial(material);
        group->SetCastShadows(true);
        return group;
    };
    struct ForestBlock
    {
        StaticModelGroup* mushrooms_{};
        StaticModelGroup* trunks_{};
        StaticModelGroup* leaves_[3]{};
    };
    ForestBlock blocks[7][7];
    for (auto& row : blocks)
    {
        for (ForestBlock& block : row)
        {
            block.mushrooms_ =
                createGroup("Models/Mushroom.mdl", cache->GetResource<Material>("Materials/Mushroom.xml"));
            block.trunks_ = createGroup("Models/Cylinder.mdl", trunkMaterial);
            for (int i = 0; i < 3; ++i)
                block.leaves_[i] = createGroup("Models/Cone.mdl", leavesMaterials[i]);
        }
    }

    const auto createPart = [&](Node* parent, StaticModelGroup* group, const Vector3& position,
                                const Quaternion& rotation, const Vector3& scale)
    {
        Node* node = parent->CreateChild();
        node->SetTransform(position, rotation, scale);
        group->AddInstanceNode(node);
    };

    RandomEngine random(1);
    for (int z = -10; z <= 10; ++z)
    {
        for (int x = -10; x <= 10; ++x)
        {
            const Vector3 position(
                x * 7.0f + random.GetFloat(-2.5f, 2.5f), 0.0f, z * 7.0f + random.GetFloat(-2.5f, 2.5f));
            const ForestBlock& block = blocks[(z + 10) / 3][(x + 10) / 3];
            createPart(scene_, block.mushrooms_,
                position + Vector3(2.0f, 0.0f, 1.0f), Quaternion(random.GetFloat(0.0f, 360.0f), Vector3::UP),
                Vector3::ONE * random.GetFloat(0.15f, 0.4f));

            if (x == 0) // Path through the forest
                continue;

            Node* tree = scene_->CreateChild("Tree");
            tree->SetPosition(position);
            tree->SetScale(random.GetFloat(0.8f, 1.5f));
            StaticModelGroup* treeLeaves = block.leaves_[random.GetUInt(3)];

            createPart(tree, block.trunks_, Vector3(0.0f, 3.0f, 0.0f), Quaternion::IDENTITY,
                Vector3(0.45f, 6.0f, 0.45f));
            const int numTiers = 8;
            for (int i = 0; i < numTiers; ++i)
            {
                const float width = Lerp(4.2f, 0.7f, i / (numTiers - 1.0f)) * random.GetFloat(0.85f, 1.15f);
                const Quaternion rotation(
                    random.GetFloat(-7.0f, 7.0f), random.GetFloat(0.0f, 360.0f), random.GetFloat(-7.0f, 7.0f));
                createPart(tree, treeLeaves, Vector3(0.0f, 3.5f + i * 1.0f, 0.0f), rotation,
                    Vector3(width, 1.7f, width));
            }
        }
    }

    cameraNode_ = scene_->CreateChild("Camera");
    cameraNode_->CreateComponent<FreeFlyController>();
    cameraNode_->CreateComponent<Camera>()->SetFarClip(500.0f);
    cameraNode_->SetPosition(Vector3(2.0f, 2.0f, -50.0f));
    cameraNode_->SetRotation(Quaternion(-10.0f, 0.0f, 0.0f));
}

void GodRays::SetupRenderPipeline()
{
    auto* renderPipeline = scene_->CreateComponent<RenderPipeline>();
    RenderPipelineSettings settings = renderPipeline->GetSettings();
    settings.renderBufferManager_.readableDepth_ = true;
    settings.renderBufferManager_.inheritMultiSampleLevel_ = false; // The pass reads depth that is not multisampled
    settings.renderBufferManager_.colorSpace_ = RenderPipelineColorSpace::LinearHDR;
    renderPipeline->SetSettings(settings);

    // Add the pass to a copy of the default render path, before tone mapping
    auto renderPath = GetSubsystem<ResourceCache>()->GetResource<RenderPath>("RenderPaths/Default.renderpath")->Clone();
    auto pass = MakeShared<GodRaysPass>(context_);
    renderPath->AddPass(pass);
    renderPath->ReorderPass(pass, 2); // After exposure and SSAO
    renderPipeline->SetRenderPath(renderPath);
    renderPipeline->UpdateRenderPathParameter(COLOR_NAME, Color(1.0f, 0.75f, 0.45f));

    renderPipeline->SetRenderPassEnabled("Postprocess: SSAO", true);
    // Bright light needs a soft roll-off instead of a hard clip at white
    renderPipeline->UpdateRenderPathParameter("Tone Mapping: Mode", 3); // Uncharted2
    renderPipeline->SetRenderPassEnabled("Postprocess: FXAA v3", true);
}

void GodRays::Update(float timeStep)
{
    auto* input = GetSubsystem<Input>();
    auto* renderPipeline = scene_->GetComponent<RenderPipeline>();

    if (input->GetKeyPress(KEY_R))
    {
        raysEnabled_ = !raysEnabled_;
        renderPipeline->SetRenderPassEnabled(PASS_NAME, raysEnabled_);
    }

    const float sunSpeed = 20.0f;
    const int sunMove = static_cast<int>(input->GetKeyDown(KEY_X)) - static_cast<int>(input->GetKeyDown(KEY_Z));
    lightNode_->Rotate(Quaternion(sunMove * sunSpeed * timeStep, Vector3::UP), TS_WORLD);
    renderPipeline->UpdateRenderPathParameter(DIRECTION_NAME, lightNode_->GetWorldDirection());
}
