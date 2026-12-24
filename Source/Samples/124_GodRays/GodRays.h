// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once

#include "Sample.h"

#include <Urho3D/RenderPipeline/RenderBuffer.h>
#include <Urho3D/RenderPipeline/RenderPass.h>

/// Post-process pass that adds light shafts from the sun. Needs readable depth.
class GodRaysPass : public RenderPass
{
    URHO3D_OBJECT(GodRaysPass, RenderPass);

public:
    explicit GodRaysPass(Context* context);
    static void RegisterObject(Context* context);

    void CollectParameters(StringVariantMap& params) const override;
    void UpdateParameters(const RenderPipelineSettings& settings, const StringVariantMap& params) override;
    void Update(const SharedRenderPassState& sharedState) override;
    void Render(const SharedRenderPassState& sharedState) override;

private:
    Vector3 lightDirection_;
    Color color_;

    /// Small buffers, so the cost of the rays is almost independent of the screen size.
    SharedPtr<RenderBuffer> buffers_[2];

    struct PipelineStateCache
    {
        StaticPipelineStateId mask_{};
        StaticPipelineStateId blur_{};
        StaticPipelineStateId combine_{};
    };
    ea::optional<PipelineStateCache> pipelineStates_;
};

/// Light shafts between the trees of a forest, made by a custom render pass.
class GodRays : public Sample
{
    URHO3D_OBJECT(GodRays, Sample);

public:
    explicit GodRays(Context* context);

    void Start() override;

private:
    void CreateScene();
    void SetupRenderPipeline();
    void Update(float timeStep) override;

    SharedPtr<Node> lightNode_;
    bool raysEnabled_{true};
};
