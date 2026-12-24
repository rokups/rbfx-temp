// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "VolumetricFog.h"

#include <Urho3D/Core/Context.h>
#include <Urho3D/Graphics/Camera.h>
#include <Urho3D/Graphics/Light.h>
#include <Urho3D/Graphics/Material.h>
#include <Urho3D/Graphics/Model.h>
#include <Urho3D/Graphics/Octree.h>
#include <Urho3D/Graphics/StaticModel.h>
#include <Urho3D/Graphics/Texture3D.h>
#include <Urho3D/Graphics/Zone.h>
#include <Urho3D/Input/FreeFlyController.h>
#include <Urho3D/Input/Input.h>
#include <Urho3D/Math/RandomEngine.h>
#include <Urho3D/RenderAPI/RenderDevice.h>
#include <Urho3D/RenderPipeline/DefaultRenderPipeline.h>
#include <Urho3D/RenderPipeline/DrawableProcessor.h>
#include <Urho3D/RenderPipeline/LightProcessor.h>
#include <Urho3D/RenderPipeline/RenderBufferManager.h>
#include <Urho3D/RenderPipeline/RenderPath.h>
#include <Urho3D/RenderPipeline/RenderPipeline.h>
#include <Urho3D/RenderPipeline/SceneProcessor.h>
#include <Urho3D/RenderPipeline/ShaderConsts.h>
#include <Urho3D/RenderPipeline/SharedRenderPassState.h>
#include <Urho3D/Resource/ResourceCache.h>
#include <Urho3D/Scene/Scene.h>
#include <Urho3D/UI/Font.h>
#include <Urho3D/UI/Text.h>

#include <Urho3D/DebugNew.h>

namespace
{

const ea::string PASS_NAME{"Postprocess: Volumetric Fog"};
const ea::string BOX_MIN_NAME{"Volumetric Fog: Box Min"};
const ea::string BOX_MAX_NAME{"Volumetric Fog: Box Max"};
const ea::string DENSITY_NAME{"Volumetric Fog: Density"};

/// Color of the light that the fog scatters, in linear space.
const Vector3 FOG_COLOR{0.79f, 0.89f, 1.0f};
const Vector3 NOISE_WIND{0.0175f, 0.0f, 0.00875f};

}

VolumetricFogPass::VolumetricFogPass(Context* context)
    : RenderPass(context)
{
    attributes_.passName_ = PASS_NAME;
}

void VolumetricFogPass::RegisterObject(Context* context)
{
    context->AddFactoryReflection<VolumetricFogPass>(Category_RenderPass);

    URHO3D_COPY_BASE_ATTRIBUTES(RenderPass);
    URHO3D_UPDATE_ATTRIBUTE_DEFAULT_VALUE("Pass Name", PASS_NAME);
}

void VolumetricFogPass::CollectParameters(StringVariantMap& params) const
{
    DeclareParameter(BOX_MIN_NAME, -Vector3::ONE, params);
    DeclareParameter(BOX_MAX_NAME, Vector3::ONE, params);
    DeclareParameter(DENSITY_NAME, 0.0f, params);
}

void VolumetricFogPass::InitializeView(RenderPipelineView* view)
{
    view_ = view;
}

void VolumetricFogPass::UpdateParameters(const RenderPipelineSettings& settings, const StringVariantMap& params)
{
    boxMin_ = LoadParameter(BOX_MIN_NAME, params).GetVector3();
    boxMax_ = LoadParameter(BOX_MAX_NAME, params).GetVector3();
    density_ = LoadParameter(DENSITY_NAME, params).GetFloat();
}

void VolumetricFogPass::Update(const SharedRenderPassState& sharedState)
{
    if (buffers_[0])
        return;

    const RenderBufferParams params{TextureFormat::TEX_FORMAT_RGBA16_FLOAT, 1, RenderBufferFlag::BilinearFiltering};
    for (SharedPtr<RenderBuffer>& buffer : buffers_)
        buffer = sharedState.renderBufferManager_->CreateColorBuffer(params, Vector2::ONE / 2.0f);
    CreateNoiseTexture();
}

void VolumetricFogPass::CreateNoiseTexture()
{
    // Two octaves of smooth noise that repeats without a seam
    static const int size = 64;
    static const int numCells[] = {8, 22};
    static const float weights[] = {0.65f, 0.35f};

    RandomEngine random(1);
    ea::vector<float> noise(size * size * size);
    for (int octave = 0; octave < 2; ++octave)
    {
        const int n = numCells[octave];
        ea::vector<float> cells(n * n * n);
        for (float& cell : cells)
            cell = random.GetFloat(0.0f, 1.0f);

        for (int i = 0; i < size * size * size; ++i)
        {
            const Vector3 position = Vector3(i % size, i / size % size, i / size / size) * n / size;
            const IntVector3 base = VectorFloorToInt(position);
            const Vector3 fraction = position - base.ToVector3();
            for (int corner = 0; corner < 8; ++corner)
            {
                const IntVector3 offset{corner & 1, corner >> 1 & 1, corner >> 2};
                const IntVector3 cell = base + offset;
                float weight = weights[octave];
                for (int axis = 0; axis < 3; ++axis)
                {
                    const float t = SmoothStep(0.0f, 1.0f, fraction.Data()[axis]);
                    weight *= offset.Data()[axis] ? t : 1.0f - t;
                }
                noise[i] += weight * cells[(cell.z_ % n * n + cell.y_ % n) * n + cell.x_ % n];
            }
        }
    }

    // The texture has half of the density multiplier
    ea::vector<unsigned char> data(noise.size());
    for (unsigned i = 0; i < data.size(); ++i)
        data[i] = static_cast<unsigned char>(Lerp(0.2f, 0.8f, SmoothStep(0.2f, 0.8f, noise[i])) * 255.0f);

    noiseTexture_ = MakeShared<Texture3D>(context_);
    noiseTexture_->SetNumLevels(1);
    noiseTexture_->SetSize(size, size, size, TextureFormat::TEX_FORMAT_R8_UNORM);
    noiseTexture_->SetData(0, 0, 0, 0, size, size, size, data.data());
}

void VolumetricFogPass::CreatePipelineStates(RenderBufferManager* bufferManager)
{
    SamplerStateDesc shadowSampler = SamplerStateDesc::Bilinear();
    shadowSampler.shadowCompare_ = true;
    const NamedSamplerStateDesc fogSamplers[] = {
        {ShaderResources::DepthBuffer, SamplerStateDesc::Nearest()},
        {"Noise", SamplerStateDesc::Bilinear(TextureAddressMode::ADDRESS_WRAP)},
        {ShaderResources::ShadowMap, shadowSampler},
    };
    const NamedSamplerStateDesc filterSamplers[] = {
        {ShaderResources::DepthBuffer, SamplerStateDesc::Nearest()},
        {ShaderResources::Albedo, SamplerStateDesc::Nearest()},
    };

    const char* shader = "v2/P_VolumetricFog";
    pipelineStates_ = PipelineStateCache{};
    pipelineStates_->ambient_ =
        bufferManager->CreateQuadPipelineState(BLEND_REPLACE, shader, "AMBIENT", ea::span{fogSamplers}.first(2));
    pipelineStates_->blur_ = bufferManager->CreateQuadPipelineState(BLEND_REPLACE, shader, "BLUR", filterSamplers);
    pipelineStates_->combine_ =
        bufferManager->CreateQuadPipelineState(BLEND_PREMULALPHA, shader, "COMBINE", filterSamplers);

    static const char* typeDefines[] = {"URHO3D_LIGHT_DIRECTIONAL", "URHO3D_LIGHT_SPOT", "URHO3D_LIGHT_POINT"};
    for (const LightType type : {LIGHT_DIRECTIONAL, LIGHT_SPOT, LIGHT_POINT})
    {
        const ea::string defines = typeDefines[type];
        pipelineStates_->lights_[type][0] =
            bufferManager->CreateQuadPipelineState(BLEND_ADD, shader, defines, ea::span{fogSamplers}.first(2));
        pipelineStates_->lights_[type][1] =
            bufferManager->CreateQuadPipelineState(BLEND_ADD, shader, defines + " URHO3D_HAS_SHADOW", fogSamplers);
    }
}

void VolumetricFogPass::Render(const SharedRenderPassState& sharedState)
{
    Camera* camera = sharedState.renderCamera_;
    RenderBufferManager* bufferManager = sharedState.renderBufferManager_;
    RawTexture* depthTexture = bufferManager->GetDepthStencilTexture();
    auto* view = dynamic_cast<DefaultRenderPipelineView*>(view_.Get());
    if (!camera || !depthTexture || !view || density_ <= 0.0f)
        return;

    if (!pipelineStates_)
        CreatePipelineStates(bufferManager);

    const bool linearSpace = sharedState.renderPipelineInterface_->IsLinearColorSpace();
    const bool isOpenGL = GetSubsystem<RenderDevice>()->GetBackend() == RenderBackend::OpenGL;
    const bool isTopAtZero = isOpenGL == camera->GetFlipVertical();
    const Node* cameraNode = camera->GetNode();
    const float nearClip = camera->GetNearClip();
    const float farClip = camera->GetFarClip();
    const float farUp = farClip * Tan(camera->GetFov() * 0.5f) / camera->GetZoom();
    const Vector2 bufferTexelSize = Vector2::ONE / buffers_[0]->GetTexture()->GetParams().size_.ToIntVector2().ToVector2();

    const Vector3 ambient = camera->GetZone() ? camera->GetZone()->GetAmbientLighting() : Vector3::ZERO;
    const Vector3 ambientColor = linearSpace ? ambient : Color(ambient).LinearToGamma().ToVector3();

    const Vector3 farCenter = cameraNode->GetWorldDirection() * farClip;
    const Vector3 noiseOffset = NOISE_WIND * camera->GetScene()->GetElapsedTime();
    ea::vector<ShaderParameterDesc> parameters = {
        {"FogCameraPos", Vector4(cameraNode->GetWorldPosition(), 1.0f)},
        {"FarCenter", Vector4(farCenter, 0.0f)},
        {"FarRight", Vector4(cameraNode->GetWorldRight() * farUp * camera->GetAspectRatio(), 0.0f)},
        {"FarUp", Vector4(cameraNode->GetWorldUp() * (isTopAtZero ? farUp : -farUp), 0.0f)},
        {"FogParams1", Vector4(farClip / (farClip - nearClip), -nearClip / (farClip - nearClip), bufferTexelSize.x_, bufferTexelSize.y_)},
        {"BoxMin", Vector4(boxMin_, density_)},
        {"BoxMax", Vector4(boxMax_, 0.0f)},
        {"NoiseOffset", Vector4(noiseOffset, 0.0f)},
        {"FogAmbient", Vector4(ambientColor * FOG_COLOR, 0.0f)},
    };
    const unsigned numCommonParameters = parameters.size();

    ShaderResourceDesc resources[] = {
        {ShaderResources::DepthBuffer, depthTexture},
        {"Noise", noiseTexture_},
        {ShaderResources::ShadowMap, nullptr},
    };

    bufferManager->SetRenderTargets(nullptr, {buffers_[0]});
    bufferManager->DrawViewportQuad("Fog ambient", pipelineStates_->ambient_, resources, parameters);

    for (const LightProcessor* lightProcessor : view->GetSceneProcessor()->GetDrawableProcessor()->GetLightProcessors())
    {
        const CookedLightParams& light = lightProcessor->GetParams();
        const LightType type = lightProcessor->GetLight()->GetLightType();
        const bool hasShadow = lightProcessor->HasShadow() && light.shadowMap_;

        parameters.resize(numCommonParameters);
        parameters.push_back({"LightDir", light.direction_});
        parameters.push_back({"LightPos", Vector4(light.position_, light.inverseRange_)});
        parameters.push_back({"LightColor", Vector4(light.GetColor(linearSpace) * FOG_COLOR, 0.0f)});
        parameters.push_back({"SpotAngle", Vector2(light.spotCutoff_, light.inverseSpotCutoff_)});
        if (hasShadow)
        {
            parameters.push_back({"LightMatrices", light.lightMatrices_[0]});
            parameters.push_back({"LightMatrix1", light.lightMatrices_[1]});
            parameters.push_back({"LightMatrix2", light.lightMatrices_[2]});
            parameters.push_back({"LightMatrix3", light.lightMatrices_[3]});
            parameters.push_back({"ShadowCubeAdjust", light.shadowCubeAdjust_});
            parameters.push_back({"ShadowCubeUVBias", light.shadowCubeUVBias_});
            parameters.push_back({"ShadowDepthFade", light.shadowDepthFade_});
            parameters.push_back({"ShadowIntensity", light.shadowIntensity_});
            parameters.push_back({"ShadowSplits", light.shadowSplitDistances_});
        }
        resources[2].texture_ = hasShadow ? light.shadowMap_ : nullptr;
        bufferManager->DrawViewportQuad("Fog light", pipelineStates_->lights_[type][hasShadow], resources, parameters);
    }

    parameters.resize(numCommonParameters);
    ShaderResourceDesc filterResources[] = {
        {ShaderResources::DepthBuffer, depthTexture},
        {ShaderResources::Albedo, buffers_[0]->GetTexture()},
    };
    bufferManager->SetRenderTargets(nullptr, {buffers_[1]});
    bufferManager->DrawViewportQuad("Fog blur", pipelineStates_->blur_, filterResources, parameters);

    filterResources[1].texture_ = buffers_[1]->GetTexture();
    // Without the depth buffer, because the shader reads it
    bufferManager->SetRenderTargets(nullptr, {bufferManager->GetColorOutput()});
    bufferManager->DrawViewportQuad("Add fog", pipelineStates_->combine_, filterResources, parameters);
}

VolumetricFog::VolumetricFog(Context* context)
    : Sample(context)
{
    if (!context->IsReflected<VolumetricFogPass>())
        VolumetricFogPass::RegisterObject(context);
}

void VolumetricFog::Start()
{
    Sample::Start();

    CreateScene();
    SetViewport(0, new Viewport(context_, scene_, cameraNode_->GetComponent<Camera>()));

    auto* text = GetUIRoot()->CreateChild<Text>();
    text->SetText("Use WASD/QE keys and mouse/touch to move\nZ/X to change the density, R to toggle the fog");
    text->SetFont(GetSubsystem<ResourceCache>()->GetResource<Font>("Fonts/Anonymous Pro.ttf"), 15);
    text->SetTextAlignment(HA_CENTER);
    text->SetHorizontalAlignment(HA_CENTER);
    text->SetPosition(0, 20);

    SetMouseMode(MM_RELATIVE);
    SetMouseVisible(false);
}

void VolumetricFog::CreateScene()
{
    auto* cache = GetSubsystem<ResourceCache>();

    scene_ = new Scene(context_);
    scene_->CreateComponent<Octree>();

    auto* renderPipeline = scene_->CreateComponent<RenderPipeline>();
    RenderPipelineSettings settings = renderPipeline->GetSettings();
    settings.renderBufferManager_.readableDepth_ = true; // The fog stops at the surfaces
    settings.renderBufferManager_.inheritMultiSampleLevel_ = false; // The shader reads depth that is not multisampled
    settings.renderBufferManager_.colorSpace_ = RenderPipelineColorSpace::LinearHDR;
    renderPipeline->SetSettings(settings);

    // Add the pass to a copy of the default render path, before bloom and tone mapping
    auto renderPath = cache->GetResource<RenderPath>("RenderPaths/Default.renderpath")->Clone();
    auto pass = MakeShared<VolumetricFogPass>(context_);
    renderPath->AddPass(pass);
    renderPath->ReorderPass(pass, 2); // After exposure and SSAO
    renderPipeline->SetRenderPath(renderPath);
    renderPipeline->UpdateRenderPathParameter(BOX_MIN_NAME, Vector3(-11.5f, 0.0f, -30.0f));
    renderPipeline->UpdateRenderPathParameter(BOX_MAX_NAME, Vector3(11.5f, 10.0f, 30.0f));

    // Bright light needs a soft roll-off instead of a hard clip at white
    renderPipeline->UpdateRenderPathParameter("Tone Mapping: Mode", 3); // Uncharted2
    renderPipeline->SetRenderPassEnabled("Postprocess: Bloom", true);
    renderPipeline->SetRenderPassEnabled("Postprocess: FXAA v3", true);

    auto* zone = scene_->CreateChild("Zone")->CreateComponent<Zone>();
    zone->SetBoundingBox(BoundingBox(-1000.0f, 1000.0f));
    zone->SetAmbientColor(Color(0.4f, 0.45f, 0.55f));
    zone->SetFogColor(Color(0.3f, 0.4f, 0.55f));
    zone->SetFogStart(200.0f);
    zone->SetFogEnd(300.0f);

    const auto createStone = [&](float tilingU, float tilingV, const Color& color)
    {
        auto material = cache->GetResource<Material>("Materials/Stone.xml")->Clone();
        material->SetUVTransform(Vector2::ZERO, 0.0f, Vector2(tilingU, tilingV));
        material->SetShaderParameter("MatDiffColor", color);
        return material;
    };
    const auto floorMaterial = createStone(6.0f, 15.0f, Color(1.0f, 0.95f, 0.85f));
    const auto wallMaterial = createStone(15.0f, 2.5f, Color(1.0f, 0.95f, 0.85f));
    const auto columnMaterial = createStone(1.0f, 2.5f, Color(1.3f, 1.25f, 1.1f));

    const auto createObject = [&](const char* model, Material* material, const Vector3& position, const Vector3& scale)
    {
        Node* node = scene_->CreateChild();
        node->SetPosition(position);
        node->SetScale(scale);
        auto* object = node->CreateComponent<StaticModel>();
        object->SetModel(cache->GetResource<Model>(model));
        object->SetMaterial(material);
        object->SetCastShadows(true);
        return object;
    };

    // Hall with two rows of columns and a row of openings in the roof
    const char* box = "Models/Box.mdl";
    createObject(box, floorMaterial, Vector3(0.0f, -0.5f, 0.0f), Vector3(24.0f, 1.0f, 60.0f));
    createObject(box, wallMaterial, Vector3(-12.0f, 5.0f, 0.0f), Vector3(1.0f, 10.0f, 60.0f));
    createObject(box, wallMaterial, Vector3(12.0f, 5.0f, 0.0f), Vector3(1.0f, 10.0f, 60.0f));
    createObject(box, wallMaterial, Vector3(0.0f, 5.0f, 30.0f), Vector3(24.0f, 10.0f, 1.0f));
    createObject(box, floorMaterial, Vector3(-7.0f, 10.0f, 0.0f), Vector3(10.0f, 0.5f, 60.0f));
    createObject(box, floorMaterial, Vector3(7.0f, 10.0f, 0.0f), Vector3(10.0f, 0.5f, 60.0f));
    for (int i = 0; i < 10; ++i)
    {
        const float z = -27.0f + i * 6.0f;
        // No openings near the camera
        createObject(box, columnMaterial, Vector3(0.0f, 10.0f, z), Vector3(4.0f, 0.5f, i < 3 ? 6.0f : 4.0f));
        createObject(box, columnMaterial, Vector3(0.0f, 9.4f, z), Vector3(23.0f, 0.8f, 0.8f));
        for (const float x : {-6.0f, 6.0f})
        {
            createObject("Models/Cylinder.mdl", columnMaterial, Vector3(x, 4.5f, z), Vector3(1.2f, 9.0f, 1.2f));
            createObject(box, columnMaterial, Vector3(x, 0.3f, z), Vector3(2.0f, 0.6f, 2.0f));
            createObject("Models/Cylinder.mdl", columnMaterial, Vector3(x, 0.75f, z), Vector3(1.6f, 0.3f, 1.6f));
            createObject("Models/Cylinder.mdl", columnMaterial, Vector3(x, 8.6f, z), Vector3(1.6f, 0.3f, 1.6f));
            createObject(box, columnMaterial, Vector3(x, 8.85f, z), Vector3(2.0f, 0.4f, 2.0f));
        }
    }

    Node* sunNode = scene_->CreateChild("Sun");
    sunNode->SetDirection(Vector3(0.45f, -1.0f, -0.15f));
    auto* sun = sunNode->CreateComponent<Light>();
    sun->SetLightType(LIGHT_DIRECTIONAL);
    sun->SetColor(Color(1.0f, 0.9f, 0.7f));
    sun->SetBrightness(3.0f);
    sun->SetCastShadows(true);
    sun->SetShadowBias(BiasParameters(0.00025f, 0.5f));
    sun->SetShadowCascade(CascadeParameters(10.0f, 25.0f, 50.0f, 100.0f, 0.8f));

    spotNode_ = scene_->CreateChild("SpotLight");
    spotNode_->SetPosition(Vector3(-3.0f, 9.5f, -6.0f));
    auto* spot = spotNode_->CreateComponent<Light>();
    spot->SetLightType(LIGHT_SPOT);
    spot->SetColor(Color(0.3f, 0.6f, 1.0f));
    spot->SetBrightness(3.0f);
    spot->SetRange(20.0f);
    spot->SetFov(30.0f);
    spot->SetCastShadows(true);

    pointNode_ = scene_->CreateChild("PointLight");
    auto* point = pointNode_->CreateComponent<Light>();
    point->SetLightType(LIGHT_POINT);
    point->SetColor(Color(1.0f, 0.35f, 0.15f));
    point->SetBrightness(1.2f);
    point->SetRange(10.0f);
    point->SetCastShadows(true);

    StaticModel* lamp = createObject("Models/Sphere.mdl",
        cache->GetResource<Material>("Materials/Constant/GlowingRed.xml"), Vector3::ZERO, Vector3::ONE * 0.3f);
    lamp->SetCastShadows(false);
    lamp->GetNode()->SetParent(pointNode_);

    cameraNode_ = scene_->CreateChild("Camera");
    cameraNode_->CreateComponent<FreeFlyController>();
    cameraNode_->CreateComponent<Camera>()->SetFarClip(300.0f);
    cameraNode_->SetPosition(Vector3(-1.0f, 3.0f, -29.0f));
    cameraNode_->SetRotation(Quaternion(-5.0f, 3.0f, 0.0f));
}

void VolumetricFog::Update(float timeStep)
{
    auto* input = GetSubsystem<Input>();

    auto* renderPipeline = scene_->GetComponent<RenderPipeline>();

    if (input->GetKeyPress(KEY_R))
    {
        fogEnabled_ = !fogEnabled_;
        renderPipeline->SetRenderPassEnabled(PASS_NAME, fogEnabled_);
    }

    const int densityChange = static_cast<int>(input->GetKeyDown(KEY_X)) - static_cast<int>(input->GetKeyDown(KEY_Z));
    density_ = Clamp(density_ + densityChange * 0.05f * timeStep, 0.0f, 0.3f);
    renderPipeline->UpdateRenderPathParameter(DENSITY_NAME, density_);

    const float time = scene_->GetElapsedTime();
    spotNode_->SetRotation(Quaternion(90.0f + 25.0f * Sin(time * 25.0f), Vector3::RIGHT));
    // The light goes around a column, so its shadow moves through the fog
    pointNode_->SetPosition(Vector3(6.0f + 2.5f * Cos(time * 40.0f), 2.0f, -12.0f + 2.5f * Sin(time * 40.0f)));
}
