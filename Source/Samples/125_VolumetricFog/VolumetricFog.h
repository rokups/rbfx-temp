// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once

#include "Sample.h"

#include <Urho3D/RenderPipeline/RenderBuffer.h>
#include <Urho3D/RenderPipeline/RenderPass.h>

namespace Urho3D
{

class Texture3D;

}

/// Pass that fills a box with fog, lit by all visible lights. Needs readable depth.
/// The fog is drawn in half of the resolution with few samples, then a blur removes the dither pattern.
class VolumetricFogPass : public RenderPass
{
    URHO3D_OBJECT(VolumetricFogPass, RenderPass);

public:
    explicit VolumetricFogPass(Context* context);
    static void RegisterObject(Context* context);

    void CollectParameters(StringVariantMap& params) const override;
    void InitializeView(RenderPipelineView* view) override;
    void UpdateParameters(const RenderPipelineSettings& settings, const StringVariantMap& params) override;
    void Update(const SharedRenderPassState& sharedState) override;
    void Render(const SharedRenderPassState& sharedState) override;

private:
    void CreateNoiseTexture();
    void CreatePipelineStates(RenderBufferManager* bufferManager);

    WeakPtr<RenderPipelineView> view_;
    Vector3 boxMin_;
    Vector3 boxMax_;
    float density_{};

    SharedPtr<RenderBuffer> buffers_[2];
    SharedPtr<Texture3D> noiseTexture_;

    struct PipelineStateCache
    {
        StaticPipelineStateId ambient_{};
        /// Indexed by light type and presence of shadow.
        StaticPipelineStateId lights_[3][2]{};
        StaticPipelineStateId blur_{};
        StaticPipelineStateId combine_{};
    };
    ea::optional<PipelineStateCache> pipelineStates_;
};

/// Hall with fog and shadows from the sun, a spot light and a point light.
class VolumetricFog : public Sample
{
    URHO3D_OBJECT(VolumetricFog, Sample);

public:
    explicit VolumetricFog(Context* context);

    void Start() override;

private:
    void CreateScene();
    void Update(float timeStep) override;

    SharedPtr<Node> spotNode_;
    SharedPtr<Node> pointNode_;
    float density_{0.04f};
    bool fogEnabled_{true};
};
