// Copyright (c) 2017-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "Urho3D/Precompiled.h"

#include "Urho3D/Core/Context.h"
#include "Urho3D/Core/IteratorRange.h"
#include "Urho3D/Graphics/Drawable.h"
#include "Urho3D/RenderAPI/DrawCommandQueue.h"
#include "Urho3D/Graphics/OcclusionBuffer.h"
#include "Urho3D/Graphics/Octree.h"
#include "Urho3D/Graphics/OctreeQuery.h"
#include "Urho3D/Graphics/ProjectedDecal.h"
#include "Urho3D/Graphics/ReflectionProbe.h"
#include "Urho3D/Graphics/Renderer.h"
#include "Urho3D/Graphics/RenderSurface.h"
#include "Urho3D/Graphics/Technique.h"
#include "Urho3D/Graphics/Texture2D.h"
#include "Urho3D/Graphics/Texture2DArray.h"
#include "Urho3D/Graphics/Viewport.h"
#include "Urho3D/RenderPipeline/BatchCompositor.h"
#include "Urho3D/RenderPipeline/BatchRenderer.h"
#include "Urho3D/RenderPipeline/CameraProcessor.h"
#include "Urho3D/RenderPipeline/DrawableProcessor.h"
#include "Urho3D/RenderPipeline/InstancingBuffer.h"
#include "Urho3D/RenderPipeline/LightProcessor.h"
#include "Urho3D/RenderPipeline/PipelineBatchSortKey.h"
#include "Urho3D/RenderPipeline/PipelineStateBuilder.h"
#include "Urho3D/RenderPipeline/RenderPipelineDebugger.h"
#include "Urho3D/RenderPipeline/RenderPipelineDefs.h"
#include "Urho3D/RenderPipeline/ScenePass.h"
#include "Urho3D/RenderPipeline/SceneProcessor.h"
#include "Urho3D/Graphics/OutlineGroup.h"
#include "Urho3D/IO/Log.h"
#include "Urho3D/RenderPipeline/ShaderConsts.h"
#include "Urho3D/RenderPipeline/ShadowMapAllocator.h"
#include "Urho3D/RenderAPI/RenderContext.h"
#include "Urho3D/RenderAPI/RenderDevice.h"
#include "Urho3D/RenderAPI/RenderScope.h"
#include "Urho3D/Scene/Scene.h"

#include <EASTL/sort.h>
#include <EASTL/vector_map.h>

#include "Urho3D/DebugNew.h"

namespace Urho3D
{

namespace
{

/// The shader has the same value in ApplyDecals.
constexpr int DecalLayerSize = 512;

class OccluderOctreeQuery : public FrustumOctreeQuery
{
public:
    /// Construct with frustum and query parameters.
    OccluderOctreeQuery(ea::vector<Drawable*>& result, const Frustum& frustum, unsigned viewMask = DEFAULT_VIEWMASK) :
        FrustumOctreeQuery(result, frustum, DRAWABLE_GEOMETRY, viewMask)
    {
    }

    /// Intersection test for drawables.
    void TestDrawables(Drawable** start, Drawable** end, bool inside) override
    {
        for (Drawable* drawable : MakeIteratorRange(start, end))
        {
            const DrawableFlags flags = drawable->GetDrawableFlags();
            if (flags == DRAWABLE_GEOMETRY && drawable->IsOccluder() && (drawable->GetViewMask() & viewMask_))
            {
                if (inside || frustum_.IsInsideFast(drawable->GetWorldBoundingBox()))
                    result_.push_back(drawable);
            }
        }
    }
};

class OccludedFrustumOctreeQuery : public FrustumOctreeQuery
{
public:
    /// Construct with frustum, occlusion buffer and query parameters.
    OccludedFrustumOctreeQuery(ea::vector<Drawable*>& result, const Frustum& frustum, OcclusionBuffer* buffer,
                               DrawableFlags drawableFlags = DRAWABLE_ANY, unsigned viewMask = DEFAULT_VIEWMASK) :
        FrustumOctreeQuery(result, frustum, drawableFlags, viewMask),
        buffer_(buffer)
    {
    }

    /// Intersection test for an octant.
    Intersection TestOctant(const BoundingBox& box, bool inside) override
    {
        if (inside)
            return buffer_->IsVisible(box) ? INSIDE : OUTSIDE;
        else
        {
            Intersection result = frustum_.IsInside(box);
            if (result != OUTSIDE && !buffer_->IsVisible(box))
                result = OUTSIDE;
            return result;
        }
    }

    /// Intersection test for drawables. Note: drawable occlusion is performed later in worker threads.
    void TestDrawables(Drawable** start, Drawable** end, bool inside) override
    {
        for (Drawable* drawable : MakeIteratorRange(start, end))
        {
            if ((drawable->GetDrawableFlags() & drawableFlags_) && (drawable->GetViewMask() & viewMask_))
            {
                if (inside || frustum_.IsInsideFast(drawable->GetWorldBoundingBox()))
                    result_.push_back(drawable);
            }
        }
    }

    /// Occlusion buffer.
    OcclusionBuffer* buffer_;
};

IntVector2 CalculateOcclusionBufferSize(unsigned size, Camera* cullCamera)
{
    const auto width = static_cast<int>(size);
    const int height = RoundToInt(size / cullCamera->GetAspectRatio());
    return { width, height };
}

BoundingBox GetViewSpaceLightBoundingBox(Light* light, Camera* camera)
{
    const Matrix3x4& view = camera->GetView();

    switch (light->GetLightType())
    {
    case LIGHT_POINT:
    {
        const Vector3 center = view * light->GetNode()->GetWorldPosition();
        const float extent = 0.58f * light->GetRange();
        return BoundingBox{ center - extent * Vector3::ONE, center + extent * Vector3::ONE };
    }
    case LIGHT_SPOT:
    {
        const Frustum lightFrustum = light->GetViewSpaceFrustum(view);
        return BoundingBox{ &lightFrustum.vertices_[4], 4 };
    }
    default:
        assert(0);
        return {};
    }
}

float GetLightSizeInPixels(Light* light, const FrameInfo& frameInfo)
{
    const auto viewSize = frameInfo.viewSize_.ToVector2();
    const LightType lightType = light->GetLightType();
    if (lightType == LIGHT_DIRECTIONAL)
        return ea::max(viewSize.x_, viewSize.y_);

    const BoundingBox lightBox = GetViewSpaceLightBoundingBox(light, frameInfo.camera_);
    const Matrix4& projection = frameInfo.camera_->GetProjection();
    const Vector2 projectionSize = 0.5f * lightBox.Projected(projection).Size() * viewSize;
    return ea::max(projectionSize.x_, projectionSize.y_);
}

unsigned GetMaxShadowSplitSize(const SceneProcessorSettings& settings, unsigned pageSize, Light* light)
{
    switch (light->GetLightType())
    {
    case LIGHT_DIRECTIONAL:
        return ea::min(settings.directionalShadowSize_, light->GetNumShadowSplits() == 1 ? pageSize : pageSize / 2);
    case LIGHT_POINT:
        return ea::min(settings.pointShadowSize_, pageSize / 4);
    case LIGHT_SPOT:
    default:
        return ea::min(settings.spotShadowSize_, pageSize);
    }
}

}

SceneProcessor::SceneProcessor(RenderPipelineInterface* renderPipeline, const ea::string& shadowTechnique,
    ShadowMapAllocator* shadowMapAllocator, InstancingBuffer* instancingBuffer)
    : Object(renderPipeline->GetContext())
    , graphics_(GetSubsystem<Graphics>())
    , renderDevice_(GetSubsystem<RenderDevice>())
    , renderContext_(renderDevice_->GetRenderContext())
    , renderPipeline_(renderPipeline)
    , debugger_(renderPipeline_->GetDebugger())
    , shadowMapAllocator_(shadowMapAllocator)
    , instancingBuffer_(instancingBuffer)
    , drawQueue_(renderDevice_->GetDefaultQueue())
    , cameraProcessor_(MakeShared<CameraProcessor>(context_))
    , pipelineStateBuilder_(MakeShared<PipelineStateBuilder>(context_,
        this, cameraProcessor_, shadowMapAllocator_, instancingBuffer_))
    , drawableProcessor_(MakeShared<DrawableProcessor>(renderPipeline_))
    , batchCompositor_(MakeShared<BatchCompositor>(
        renderPipeline_, drawableProcessor_, pipelineStateBuilder_, Technique::GetPassIndex("shadow")))
    , batchRenderer_(MakeShared<BatchRenderer>(renderPipeline_, drawableProcessor_, instancingBuffer_))
    , batchStateCacheCallback_(pipelineStateBuilder_)
{
    lightTextureCache_ = MakeShared<LightTextureCache>(context_);
    // Linear colors in 8 bits have too few dark levels, so the shader converts the color
    decalTextureCache_ = MakeShared<LightTextureCache>(context_, DecalLayerSize, false);
    renderPipeline_->OnUpdateBegin.Subscribe(this, &SceneProcessor::OnUpdateBegin);
    renderPipeline_->OnRenderBegin.Subscribe(this, &SceneProcessor::OnRenderBegin);
    renderPipeline_->OnRenderEnd.Subscribe(this, &SceneProcessor::OnRenderEnd);
}

SceneProcessor::~SceneProcessor()
{

}

bool SceneProcessor::Define(const CommonFrameInfo& frameInfo)
{
    frameInfo_.frameNumber_ = 0;
    frameInfo_.timeStep_ = 0.0f;

    frameInfo_.viewport_ = frameInfo.viewport_;
    frameInfo_.renderTarget_ = frameInfo.renderTarget_;
    frameInfo_.viewRect_ = frameInfo.viewportRect_;
    frameInfo_.viewSize_ = frameInfo.viewportSize_;

    frameInfo_.scene_ = frameInfo_.viewport_->GetScene();
    frameInfo_.camera_ = frameInfo_.viewport_->GetCullCamera()
        ? frameInfo_.viewport_->GetCullCamera()
        : frameInfo_.viewport_->GetCamera();
    frameInfo_.viewReferenceNode_ = frameInfo_.camera_ ? frameInfo_.camera_->GetNode() : nullptr;

    frameInfo_.octree_ = frameInfo_.scene_
        ? frameInfo_.scene_->GetComponent<Octree>() : nullptr;
    frameInfo_.reflectionProbeManager_ = frameInfo_.octree_
        ? frameInfo_.scene_->GetOrCreateComponent<ReflectionProbeManager>() : nullptr;

    frameInfo_.additionalCameras_ = frameInfo.cameras_;

    return frameInfo_.octree_ && frameInfo_.camera_;
}

void SceneProcessor::SetRenderCameras(ea::span<Camera* const> cameras)
{
    cameraProcessor_->SetCameras(cameras);
}

void SceneProcessor::SetRenderCamera(Camera* camera)
{
    Camera* cameras[] = { camera };
    cameraProcessor_->SetCameras(cameras);
}

void SceneProcessor::SetPasses(ea::vector<SharedPtr<ScenePass>> passes)
{
    passes.erase(ea::remove(passes.begin(), passes.end(), nullptr), passes.end());
    passes_ = ea::move(passes);

    ea::vector<SharedPtr<DrawableProcessorPass>> drawableProcessorPasses(passes_.begin(), passes_.end());
    drawableProcessor_->SetPasses(ea::move(drawableProcessorPasses));
    ea::vector<SharedPtr<BatchCompositorPass>> batchCompositorPasses(passes_.begin(), passes_.end());
    batchCompositor_->SetPasses(ea::move(batchCompositorPasses));
}

void SceneProcessor::SetSettings(const ShaderProgramCompositorSettings& settings)
{
    pipelineStateBuilder_->SetSettings(settings);

    if (settings_ != settings.sceneProcessor_)
    {
        settings_ = settings.sceneProcessor_;
        drawableProcessor_->SetSettings(settings.sceneProcessor_);
        batchRenderer_->SetSettings(settings.sceneProcessor_);
        batchCompositor_->SetShadowMaterialQuality(settings.sceneProcessor_.materialQuality_);
    }
}

void SceneProcessor::Update()
{
    // Collect occluders
    currentOcclusionBuffer_ = nullptr;
    const Frustum& frustum = frameInfo_.camera_->GetFrustum();
    if (settings_.maxOccluderTriangles_ > 0)
    {
        URHO3D_PROFILE("ProcessOccluders");

        OccluderOctreeQuery occluderQuery(occluders_, frustum, frameInfo_.camera_->GetPrimaryViewMask());
        frameInfo_.octree_->GetDrawables(occluderQuery);
        drawableProcessor_->ProcessOccluders(occluders_, settings_.occluderSizeThreshold_);

        if (drawableProcessor_->HasOccluders())
        {
            if (!occlusionBuffer_)
                occlusionBuffer_ = MakeShared<OcclusionBuffer>(context_);
            const IntVector2 bufferSize = CalculateOcclusionBufferSize(settings_.occlusionBufferSize_, frameInfo_.camera_);
            occlusionBuffer_->SetSize(bufferSize.x_, bufferSize.y_, settings_.threadedOcclusion_);
            occlusionBuffer_->SetView(frameInfo_.camera_);

            DrawOccluders();
            if (occlusionBuffer_->GetNumTriangles() > 0)
                currentOcclusionBuffer_ = occlusionBuffer_;
        }
    }

    // Collect visible drawables
    if (currentOcclusionBuffer_)
    {
        URHO3D_PROFILE("QueryVisibleDrawables");
        OccludedFrustumOctreeQuery query(drawables_, frustum,
            currentOcclusionBuffer_, DRAWABLE_GEOMETRY | DRAWABLE_LIGHT, frameInfo_.camera_->GetPrimaryViewMask());
        frameInfo_.octree_->GetDrawables(query);
    }
    else
    {
        URHO3D_PROFILE("QueryVisibleDrawables");
        FrustumOctreeQuery drawableQuery(drawables_, frustum,
            DRAWABLE_GEOMETRY | DRAWABLE_LIGHT, frameInfo_.camera_->GetPrimaryViewMask());
        frameInfo_.octree_->GetDrawables(drawableQuery);
    }

    // Process drawables
    drawableProcessor_->ProcessVisibleDrawables(drawables_, currentOcclusionBuffer_ ? ea::span(&currentOcclusionBuffer_, 1u) : ea::span<OcclusionBuffer*>() );
    drawableProcessor_->ProcessLights(this);
    if (settings_.IsClusteredLighting())
        UpdateLightClusters();
    drawableProcessor_->ProcessForwardLighting();

    batchCompositor_->ComposeSceneBatches();
    if (settings_.enableShadows_)
        batchCompositor_->ComposeShadowBatches();
    if (settings_.IsDeferredLighting())
        batchCompositor_->ComposeLightVolumeBatches();
}

void SceneProcessor::UpdateLightClusters()
{
    URHO3D_PROFILE("UpdateLightClusters");

    const bool isLinear = renderPipeline_->IsLinearColorSpace();
    clusteredLights_.clear();
    clusterLightData_.clear();
    lightTextureCache_->BeginUpdate();

    // The base pass can merge one non-negative directional light, so one stays outside the clusters
    bool hasBaseLight = false;
    // The base pass clamps the color at zero. Negative lights must draw after all additive lights, so they enter
    // the clusters only if no other light is additive. The base light counts: many materials have no lit base pass.
    bool hasAdditiveLights = false;
    clusterCandidates_.clear();
    clusterShadowMap_ = nullptr;
    // Variance shadow maps have a different shader code, they stay in additive lights
    const bool enableShadows = settings_.enableShadows_ && shadowMapAllocator_->GetSamplerStateDesc().shadowCompare_;
    for (LightProcessor* lightProcessor : drawableProcessor_->GetLightProcessors())
    {
        const Light* light = lightProcessor->GetLight();
        const bool isDirectional = light->GetLightType() == LIGHT_DIRECTIONAL;
        const CookedLightParams& params = lightProcessor->GetParams();
        if (!lightProcessor->HasForwardLitGeometries())
            continue;
        // Cube cookies and textures of directional lights are not in the clusters
        if ((lightProcessor->HasShadow() && (isDirectional || !enableShadows)) || (params.lightRamp_ && isDirectional)
            || (params.lightShape_ && light->GetLightType() != LIGHT_SPOT)
            || light->GetLightMaskEffective() != M_MAX_UNSIGNED)
        {
            hasAdditiveLights = hasAdditiveLights || !light->IsNegative();
            hasBaseLight = hasBaseLight || (isDirectional && !light->IsNegative());
            continue;
        }

        // GetIntensityDivisor is not usable here: it is zero for negative lights
        const float brightness = Abs(light->GetEffectiveColor().SumRGB()) + M_EPSILON;
        const float divisor = Max(light->GetDistance(), M_MIN_NEARCLIP) / brightness;
        const unsigned group = light->IsNegative() ? 2 : (isDirectional ? 0 : 1);
        clusterCandidates_.emplace_back(group, divisor, light->GetID(), lightProcessor);
    }

    // Directional lights come first, then strong and near lights, then negative lights.
    // Weak lights drop first at the limits.
    ea::sort(clusterCandidates_.begin(), clusterCandidates_.end());
    if (clusterCandidates_.size() > LightClusterGrid::MaxLights)
    {
        const Light* firstDropped = ea::get<3>(clusterCandidates_[LightClusterGrid::MaxLights])->GetLight();
        hasAdditiveLights = hasAdditiveLights || !firstDropped->IsNegative();
        clusterCandidates_.resize(LightClusterGrid::MaxLights);
    }

    // One sampler holds one atlas page, so use the page with the most lights. Other shadowed lights stay additive.
    ea::vector_map<Texture2D*, unsigned> numLightsPerPage;
    unsigned maxLightsPerPage = 0;
    for (const auto& candidate : clusterCandidates_)
    {
        Texture2D* page = ea::get<3>(candidate)->GetShadowMap().texture_;
        if (page && ++numLightsPerPage[page] > maxLightsPerPage)
        {
            maxLightsPerPage = numLightsPerPage[page];
            clusterShadowMap_ = page;
        }
    }

    const Camera* camera = frameInfo_.camera_;
    const Vector3 cameraPosition = camera->GetNode()->GetWorldPosition();
    for (const auto& candidate : clusterCandidates_)
    {
        LightProcessor* lightProcessor = ea::get<3>(candidate);
        const Light* light = lightProcessor->GetLight();
        if (light->IsNegative() && hasAdditiveLights)
            break;

        const LightType lightType = light->GetLightType();
        const CookedLightParams& params = lightProcessor->GetParams();
        const bool isDirectional = lightType == LIGHT_DIRECTIONAL;
        if (isDirectional && !hasBaseLight && !light->IsNegative())
        {
            hasBaseLight = true;
            hasAdditiveLights = true;
            continue;
        }

        const bool hasShadow = lightProcessor->HasShadow();
        if (hasShadow && lightProcessor->GetShadowMap().texture_ != clusterShadowMap_)
        {
            hasAdditiveLights = hasAdditiveLights || !light->IsNegative();
            continue;
        }

        // LightTextureCache rejects some textures, such as render targets
        const int rampLayer = params.lightRamp_ ? lightTextureCache_->GetLayer(params.lightRamp_) : -1;
        const int cookieLayer = params.lightShape_ ? lightTextureCache_->GetLayer(params.lightShape_) : -1;
        if ((params.lightRamp_ && rampLayer < 0) || (params.lightShape_ && cookieLayer < 0))
        {
            hasAdditiveLights = hasAdditiveLights || !light->IsNegative();
            continue;
        }

        const Vector3 color = params.GetColor(isLinear);
        float cosCutoff = lightType == LIGHT_SPOT ? params.spotCutoff_ : -1.0f;
        if (cookieLayer >= 0)
        {
            // A cookie lights a square pyramid. The cone contains its corners.
            const float tanHalfFov = Tan(light->GetFov() * 0.5f);
            const float aspectRatio = light->GetAspectRatio();
            cosCutoff = 1.0f / Sqrt(1.0f + tanHalfFov * tanHalfFov * (1.0f + aspectRatio * aspectRatio));
        }

        lightProcessor->SetClustered(true);
        // A directional light is a sphere around the camera that reaches all clusters
        clusteredLights_.push_back({isDirectional ? cameraPosition : params.position_,
            isDirectional ? M_LARGE_VALUE : 1.0f / params.inverseRange_, -params.direction_,
            cosCutoff});

        // Zero inverse range marks a directional light
        const unsigned offset = clusterLightData_.size();
        clusterLightData_.resize(offset + LightClusterGrid::LightTexels, Vector4::ZERO);
        Vector4* data = &clusterLightData_[offset];
        data[0] = {params.position_, params.inverseRange_};
        data[1] = {light->IsNegative() ? -color : color, params.effectiveSpecularIntensity_};
        data[2] = {params.direction_, isDirectional ? -2.0f : params.spotCutoff_};
        data[3].x_ = isDirectional ? 1.0f : params.inverseSpotCutoff_;
        data[3].w_ = static_cast<float>(rampLayer + 1);
        if (cookieLayer >= 0)
        {
            // Negative value marks a cookie. Texels 8 and 9 give UV minus 0.5 from the position relative to the light.
            data[3].x_ = static_cast<float>(-(cookieLayer + 1));
            const Matrix4& shapeMatrix = params.lightShapeMatrix_;
            data[8] = shapeMatrix.Row(0) - shapeMatrix.Row(3) * 0.5f;
            data[9] = shapeMatrix.Row(1) - shapeMatrix.Row(3) * 0.5f;
        }
        if (!hasShadow)
            continue;

        // Shadow type and intensity, then the spot matrix rows or the point cube parameters
        data[3].y_ = lightType == LIGHT_SPOT ? 1.0f : 2.0f;
        data[3].z_ = params.shadowIntensity_.y_;
        if (lightType == LIGHT_SPOT)
        {
            for (unsigned i = 0; i < 4; ++i)
                data[4 + i] = params.lightMatrices_[0].Row(i);
        }
        else
        {
            data[4] = params.shadowCubeAdjust_;
            data[5] = {params.shadowCubeUVBias_.x_, params.shadowCubeUVBias_.y_, params.shadowDepthFade_.x_,
                params.shadowDepthFade_.y_};
        }
    }

    if (const Camera* rightEye = frameInfo_.additionalCameras_[1])
    {
        Matrix3x4 headTransform = camera->GetEffectiveWorldTransform();
        headTransform.SetTranslation(
            headTransform.Translation().Lerp(rightEye->GetEffectiveWorldTransform().Translation(), 0.5f));

        ea::array<Vector3, 2 * NUM_FRUSTUM_VERTICES> corners;
        const Frustum leftFrustum = camera->GetFrustum();
        const Frustum rightFrustum = rightEye->GetFrustum();
        ea::copy_n(leftFrustum.vertices_, NUM_FRUSTUM_VERTICES, corners.begin());
        ea::copy_n(rightFrustum.vertices_, NUM_FRUSTUM_VERTICES, corners.begin() + NUM_FRUSTUM_VERTICES);
        lightClusterGrid_.DefineStereo(headTransform, corners);
    }
    else
    {
        lightClusterGrid_.Define(camera->GetView(), camera->GetProjection(), camera->GetNearClip(),
            camera->GetFarClip(), camera->IsOrthographic());
    }
    lightClusterGrid_.Assign(clusteredLights_);

    if (lightClusterGrid_.GetNumDropped() > 0 && !isClusterOverflowReported_)
    {
        isClusterOverflowReported_ = true;
        URHO3D_LOGWARNING("Too many lights in a cluster: some lights are missing in crowded clusters");
    }

    UpdateDecalClusters();
}

void SceneProcessor::UpdateDecalClusters()
{
    URHO3D_PROFILE("UpdateDecalClusters");

    decalCandidates_.clear();
    const Camera* mainCamera = frameInfo_.camera_;
    ea::vector<Drawable*> visibleDecals;
    for (const Camera* camera : {mainCamera, static_cast<const Camera*>(frameInfo_.additionalCameras_[1])})
    {
        if (!camera)
            continue;

        FrustumOctreeQuery query(
            visibleDecals, camera->GetFrustum(), DRAWABLE_DECAL, mainCamera->GetPrimaryViewMask());
        frameInfo_.octree_->GetDrawables(query);
        for (Drawable* drawable : visibleDecals)
        {
            const BoundingBox& box = drawable->GetWorldBoundingBox();
            const float distance = mainCamera->GetDistance(box.Center());
            const float drawDistance = drawable->GetDrawDistance();
            auto decal = static_cast<ProjectedDecal*>(drawable);
            // A flat box has no inverse transform
            if (!decal->GetDiffuseTexture() || (drawDistance > 0.0f && distance > drawDistance)
                || decal->GetNode()->GetWorldTransform().Determinant() == 0.0f)
                continue;

            decalCandidates_.emplace_back(distance / box.Size().Length(), decal->GetID(), decal);
        }
    }

    // Two eyes can see the same decal. Far and small decals drop first at the limit.
    ea::sort(decalCandidates_.begin(), decalCandidates_.end());
    decalCandidates_.erase(ea::unique(decalCandidates_.begin(), decalCandidates_.end()), decalCandidates_.end());
    unsigned numDropped = 0;
    if (decalCandidates_.size() > LightClusterGrid::MaxDecals)
    {
        numDropped = decalCandidates_.size() - LightClusterGrid::MaxDecals;
        decalCandidates_.resize(LightClusterGrid::MaxDecals);
    }

    if (!decalCandidates_.empty())
        activeDecal_ = ea::get<2>(decalCandidates_.front());
    const bool hasDecals =
        activeDecal_ && activeDecal_->IsEnabledEffective() && activeDecal_->GetScene() == frameInfo_.scene_;
    if (hasClusteredDecals_ != hasDecals)
    {
        hasClusteredDecals_ = hasDecals;
        pipelineStateBuilder_->SetClusteredDecals(hasDecals);
        renderPipeline_->OnPipelineStatesInvalidated(this);
    }
    if (!hasDecals)
        return;

    // The order of the lists is the order of the blending
    ea::sort(decalCandidates_.begin(), decalCandidates_.end(), [](const auto& lhs, const auto& rhs)
    {
        const int lhsOrder = ea::get<2>(lhs)->GetSortOrder();
        const int rhsOrder = ea::get<2>(rhs)->GetSortOrder();
        return lhsOrder != rhsOrder ? lhsOrder < rhsOrder : ea::get<1>(lhs) < ea::get<1>(rhs);
    });

    const bool isLinear = renderPipeline_->IsLinearColorSpace();
    clusteredDecals_.clear();
    clusterDecalData_.clear();
    decalTextureCache_->BeginUpdate();
    for (const auto& candidate : decalCandidates_)
    {
        const ProjectedDecal* decal = ea::get<2>(candidate);
        const int diffuseLayer = decalTextureCache_->GetLayer(decal->GetDiffuseTexture(), true);
        const int normalLayer = decalTextureCache_->GetLayer(decal->GetNormalTexture());
        if (diffuseLayer < 0 || (decal->GetNormalTexture() && normalLayer < 0))
            ++numDropped;
        if (diffuseLayer < 0)
            continue;

        const Matrix3x4& transform = decal->GetNode()->GetWorldTransform();
        const Matrix3x4 worldToDecal = transform.Inverse();
        const Vector4 color = (isLinear ? decal->GetColor().GammaToLinear() : decal->GetColor()).ToVector4();
        const Rect& uvRect = decal->GetUVRect();
        // The decal has the full strength until 3/4 of the way from cosine 1 to the smallest cosine
        const float minCos = Cos(decal->GetMaxAngle());
        const float angleScale = 4.0f / (1.0f - minCos);
        const float inverseLength = 1.0f / worldToDecal.Row(2).ToVector3().Length();

        clusteredDecals_.push_back(transform);
        const unsigned offset = clusterDecalData_.size();
        clusterDecalData_.resize(offset + LightClusterGrid::LightTexels, Vector4::ZERO);
        Vector4* data = &clusterDecalData_[offset];
        for (unsigned i = 0; i < 3; ++i)
            data[i] = worldToDecal.Row(i);
        data[3] = color;
        const Vector2 uvSize = uvRect.Size();
        data[4] = {uvSize.x_, uvSize.y_, uvRect.min_.x_, uvRect.min_.y_};
        data[5] = {static_cast<float>(diffuseLayer), static_cast<float>(normalLayer), decal->GetNormalStrength(), 0.0f};
        data[6] = {angleScale * inverseLength, -minCos * angleScale, 0.0f, 0.0f};
    }
    lightClusterGrid_.AssignDecals(clusteredDecals_);

    if (numDropped + lightClusterGrid_.GetNumDroppedDecals() > 0 && !isDecalOverflowReported_)
    {
        isDecalOverflowReported_ = true;
        URHO3D_LOGWARNING("Too many decals or decal textures, or unsupported decal textures: some decals are missing");
    }
}

void SceneProcessor::PrepareInstancingBuffer()
{
    if (!instancingBuffer_->IsEnabled())
        return;

    URHO3D_PROFILE("PrepareInstancingBuffer");

    instancingBuffer_->Begin();

    const auto& visibleLights = drawableProcessor_->GetLightProcessors();

    for (LightProcessor* sceneLight : visibleLights)
    {
        for (ShadowSplitProcessor& split : sceneLight->GetMutableSplits())
            batchRenderer_->PrepareInstancingBuffer(split.GetMutableShadowBatches());
    }

    for (ScenePass* pass : passes_)
    {
        if (pass->IsEnabled())
            pass->PrepareInstancingBuffer(batchRenderer_);
    }

    instancingBuffer_->End();
}

void SceneProcessor::PrepareDrawablesBeforeRendering()
{
    drawableProcessor_->UpdateGeometries();

    if (!settings_.IsClusteredLighting())
        return;

    if (!clusterIndexTexture_)
    {
        const auto createTexture = [this](int width, int height, TextureFormat format)
        {
            auto texture = MakeShared<Texture2D>(context_);
            texture->SetNumLevels(1);
            texture->SetSize(width, height, format);
            return texture;
        };
        clusterIndexTexture_ = createTexture(
            LightClusterGrid::TextureWidth, LightClusterGrid::TextureHeight + LightClusterGrid::DecalTextureHeight,
            TextureFormat::TEX_FORMAT_RGBA8_UNORM);
        clusterLightTexture_ = createTexture(
            LightClusterGrid::LightTexels, LightClusterGrid::MaxLights + LightClusterGrid::MaxDecals,
            TextureFormat::TEX_FORMAT_RGBA32_FLOAT);

        clusterDummyShadowMap_ = MakeShared<Texture2D>(context_);
        clusterDummyShadowMap_->SetNumLevels(1);
        clusterDummyShadowMap_->SetShadowCompare(true);
        clusterDummyShadowMap_->SetSize(
            1, 1, shadowMapAllocator_->GetShadowOutputDesc().depthStencilFormat_, TextureFlag::BindDepthStencil);
    }

    // Upload on each frame, so a lost device needs no special handling
    clusterIndexTexture_->SetData(0, 0, 0, LightClusterGrid::TextureWidth, LightClusterGrid::TextureHeight,
        lightClusterGrid_.GetIndices().data());
    if (!clusteredLights_.empty())
        clusterLightTexture_->SetData(
            0, 0, 0, LightClusterGrid::LightTexels, clusteredLights_.size(), clusterLightData_.data());
    if (!hasClusteredDecals_)
        return;

    clusterIndexTexture_->SetData(0, 0, LightClusterGrid::TextureHeight, LightClusterGrid::TextureWidth,
        LightClusterGrid::DecalTextureHeight, lightClusterGrid_.GetDecalIndices().data());
    if (!clusteredDecals_.empty())
        clusterLightTexture_->SetData(0, 0, LightClusterGrid::MaxLights, LightClusterGrid::LightTexels,
            clusteredDecals_.size(), clusterDecalData_.data());
}

void SceneProcessor::RenderShadowMaps()
{
    if (!settings_.enableShadows_)
        return;

    URHO3D_PROFILE("RenderShadowMaps");

    const RenderScope renderScope(renderContext_, "SceneProcessor::RenderShadowMaps");

    const auto& lightsByShadowMap = drawableProcessor_->GetLightProcessorsByShadowMap();
    for (LightProcessor* sceneLight : lightsByShadowMap)
    {
        const RenderScope renderScopeLight(renderContext_, "Light 0x{} '{}'",
            static_cast<void*>(sceneLight->GetLight()), sceneLight->GetLight()->GetNode()->GetName());

        for (const ShadowSplitProcessor& split : sceneLight->GetSplits())
        {
            const RenderScope renderScopeSplit(renderContext_, "Split #{}", split.GetSplitIndex());

            if (RenderPipelineDebugger::IsSnapshotInProgress(debugger_))
            {
                const ea::string passName = Format("ShadowMap.[{}].{}",
                    split.GetLight()->GetFullNameDebug(), split.GetSplitIndex());
                debugger_->BeginPass(passName);
            }

            drawQueue_->Reset();
            batchRenderer_->RenderBatches({ *drawQueue_, split }, split.GetShadowBatches());
            shadowMapAllocator_->BeginShadowMapRendering(split.GetShadowMap());
            renderContext_->Execute(drawQueue_);

            if (RenderPipelineDebugger::IsSnapshotInProgress(debugger_))
            {
                debugger_->EndPass();
            }
        }
    }
}

void SceneProcessor::RenderSceneBatches(ea::string_view debugName, Camera* camera,
    const PipelineBatchGroup<PipelineBatchByState>& batchGroup, ea::span<const ShaderResourceDesc> globalResources,
    ea::span<const ShaderParameterDesc> cameraParameters, ea::span<const ShaderParameterDesc> frameParameters,
    unsigned instanceMultiplier)
{
    RenderBatchesInternal(
        debugName, camera, batchGroup, globalResources, cameraParameters, frameParameters, instanceMultiplier);
}

void SceneProcessor::RenderSceneBatches(ea::string_view debugName, Camera* camera,
    const PipelineBatchGroup<PipelineBatchBackToFront>& batchGroup, ea::span<const ShaderResourceDesc> globalResources,
    ea::span<const ShaderParameterDesc> cameraParameters, ea::span<const ShaderParameterDesc> frameParameters,
    unsigned instanceMultiplier)
{
    RenderBatchesInternal(
        debugName, camera, batchGroup, globalResources, cameraParameters, frameParameters, instanceMultiplier);
}

void SceneProcessor::RenderLightVolumeBatches(ea::string_view debugName, Camera* camera,
    ea::span<const ShaderResourceDesc> globalResources, ea::span<const ShaderParameterDesc> cameraParameters,
    ea::span<const ShaderParameterDesc> frameParameters, unsigned instanceMultiplier)
{
    if (RenderPipelineDebugger::IsSnapshotInProgress(debugger_))
        debugger_->BeginPass(debugName);

    const RenderScope renderScope(renderContext_, debugName);

    drawQueue_->Reset();

    BatchRenderingContext ctx{ *drawQueue_, *camera };
    ctx.instanceMultiplier_ = instanceMultiplier;
    ctx.globalResources_ = globalResources;
    ctx.cameraParameters_ = cameraParameters;
    ctx.frameParameters_ = frameParameters;

    batchRenderer_->RenderLightVolumeBatches(ctx, GetLightVolumeBatches());

    renderContext_->Execute(drawQueue_);

    if (RenderPipelineDebugger::IsSnapshotInProgress(debugger_))
        debugger_->EndPass();
}

template <class T>
void SceneProcessor::RenderBatchesInternal(ea::string_view debugName, Camera* camera,
    const PipelineBatchGroup<T>& batchGroup, ea::span<const ShaderResourceDesc> globalResources,
    ea::span<const ShaderParameterDesc> cameraParameters, ea::span<const ShaderParameterDesc> frameParameters,
    unsigned instanceMultiplier)
{
    if (RenderPipelineDebugger::IsSnapshotInProgress(debugger_))
        debugger_->BeginPass(debugName);

    const RenderScope renderScope(renderContext_, debugName);

    drawQueue_->Reset();

    const bool needClipping = camera->GetUseClipping() || frameInfo_.additionalCameras_[1] != nullptr;
    drawQueue_->SetClipPlaneMask(needClipping ? (1 << 0) : 0);

    BatchRenderingContext ctx{ *drawQueue_, *camera };
    ctx.instanceMultiplier_ = instanceMultiplier;
    ctx.globalResources_ = globalResources;
    ctx.cameraParameters_ = cameraParameters;
    ctx.frameParameters_ = frameParameters;

    if (settings_.IsClusteredLighting())
    {
        clusterResources_.assign(globalResources.begin(), globalResources.end());
        clusterResources_.push_back({ShaderResources::ClusterLights, clusterLightTexture_});
        clusterResources_.push_back({ShaderResources::ClusterIndices, clusterIndexTexture_});
        clusterResources_.push_back({ShaderResources::ClusterShadowMap,
            clusterShadowMap_ ? clusterShadowMap_ : clusterDummyShadowMap_.Get()});
        // The default texture stands in until the first light has a texture
        RawTexture* lightTextures = lightTextureCache_->GetTexture();
        clusterResources_.push_back({ShaderResources::ClusterLightTextures,
            lightTextures ? lightTextures : renderDevice_->GetDefaultTexture(TextureType::Texture2DArray)});
        RawTexture* decalTextures = decalTextureCache_->GetTexture();
        clusterResources_.push_back({ShaderResources::ClusterDecalTextures,
            decalTextures ? decalTextures : renderDevice_->GetDefaultTexture(TextureType::Texture2DArray)});
        ctx.globalResources_ = clusterResources_;

        clusterParameters_.assign(cameraParameters.begin(), cameraParameters.end());
        clusterParameters_.push_back({ShaderConsts::Camera_ClusterMatrix, lightClusterGrid_.GetWorldToCluster()});
        clusterParameters_.push_back({ShaderConsts::Camera_ClusterDepth, lightClusterGrid_.GetDepthParams()});
        ctx.cameraParameters_ = clusterParameters_;
    }

    if (batchGroup.scissorRect_ != IntRect::ZERO)
        drawQueue_->SetScissorRect(batchGroup.scissorRect_);
    batchRenderer_->RenderBatches(ctx, batchGroup);

    renderContext_->Execute(drawQueue_);

    if (RenderPipelineDebugger::IsSnapshotInProgress(debugger_))
        debugger_->EndPass();
}

BatchCompositorPass* SceneProcessor::GetUserPass(Object* pass) const
{
    assert(pass);
    if (pass == batchCompositor_.Get())
        return nullptr;
    return static_cast<BatchCompositorPass*>(pass);
}

void SceneProcessor::OnUpdateBegin(const CommonFrameInfo& frameInfo)
{
    frameInfo_.frameNumber_ = frameInfo.frameNumber_;
    frameInfo_.timeStep_ = frameInfo.timeStep_;

    occluders_.clear();
    drawables_.clear();

    cameraProcessor_->OnUpdateBegin(frameInfo_);
    drawableProcessor_->OnUpdateBegin(frameInfo_);
    pipelineStateBuilder_->UpdateFrameSettings(renderPipeline_->IsLinearColorSpace());
}

void SceneProcessor::OnRenderBegin(const CommonFrameInfo& frameInfo)
{
    cameraProcessor_->OnRenderBegin(frameInfo_);
}

void SceneProcessor::OnRenderEnd(const CommonFrameInfo& frameInfo)
{
    cameraProcessor_->OnRenderEnd(frameInfo_);
}

bool SceneProcessor::IsLightShadowed(Light* light)
{
    const bool shadowsEnabled = settings_.enableShadows_
        && light->GetCastShadows()
        && light->GetLightImportance() != LI_NOT_IMPORTANT
        && light->GetShadowIntensity() < 1.0f;

    if (!shadowsEnabled)
        return false;

    if (light->GetShadowDistance() > 0.0f && light->GetDistance() > light->GetShadowDistance())
        return false;

    return true;
}

unsigned SceneProcessor::GetShadowMapSize(Light* light, unsigned /*numActiveSplits*/) const
{
    const FocusParameters& parameters = light->GetShadowFocus();
    const float shadowResolutionScale = light->GetShadowResolution();
    const LightType lightType = light->GetLightType();

    const float lightSizeInPixels = GetLightSizeInPixels(light, frameInfo_);
    const unsigned pageSize = shadowMapAllocator_->GetSettings().shadowAtlasPageSize_;
    const unsigned maxShadowSize = GetMaxShadowSplitSize(settings_, pageSize, light);

    const float baseShadowSize = parameters.autoSize_ ? lightSizeInPixels : maxShadowSize;
    const auto shadowSize = NextPowerOfTwo(static_cast<unsigned>(baseShadowSize * shadowResolutionScale));

    return Clamp<unsigned>(shadowSize, SHADOW_MIN_PIXELS, maxShadowSize);
}

ShadowMapRegion SceneProcessor::AllocateTransientShadowMap(const IntVector2& size)
{
    return shadowMapAllocator_->AllocateShadowMap(size);
}

void SceneProcessor::DrawOccluders()
{
    const auto& activeOccluders = drawableProcessor_->GetOccluders();

    occlusionBuffer_->SetMaxTriangles(settings_.maxOccluderTriangles_);
    occlusionBuffer_->Clear();

    if (!occlusionBuffer_->IsThreaded())
    {
        // If not threaded, draw occluders one by one and test the next occluder against already rasterized depth
        for (unsigned i = 0; i < activeOccluders.size(); ++i)
        {
            Drawable* occluder = activeOccluders[i].drawable_;
            if (i > 0)
            {
                // For subsequent occluders, do a test against the pixel-level occlusion buffer to see if rendering is necessary
                if (!occlusionBuffer_->IsVisible(occluder->GetWorldBoundingBox()))
                    continue;
            }

            // Check for running out of triangles
            bool success = occluder->DrawOcclusion(occlusionBuffer_);
            // Draw triangles submitted by this occluder
            occlusionBuffer_->DrawTriangles();
            if (!success)
                break;
        }
    }
    else
    {
        // In threaded mode submit all triangles first, then render (cannot test in this case)
        for (unsigned i = 0; i < activeOccluders.size(); ++i)
        {
            // Check for running out of triangles
            if (!activeOccluders[i].drawable_->DrawOcclusion(occlusionBuffer_))
                break;
        }

        occlusionBuffer_->DrawTriangles();
    }

    // Finally build the depth mip levels
    occlusionBuffer_->BuildDepthHierarchy();
}

}
