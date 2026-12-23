// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Octree.h>
#include <Urho3D/Graphics/StaticModel.h>
#include <Urho3D/RenderAPI/PipelineState.h>
#include <Urho3D/RenderAPI/RawShader.h>
#include <Urho3D/RenderPipeline/LightAccumulator.h>
#include <Urho3D/RenderPipeline/PipelineBatchSortKey.h>
#include <Urho3D/Scene/Scene.h>

TEST_CASE("LightAccumulator splits lights by importance and penalty")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    scene->CreateComponent<Octree>();
    auto geometry = scene->CreateChild()->CreateComponent<StaticModel>();

    LightDataForAccumulator light;
    light.lightType_ = LIGHT_DIRECTIONAL;
    light.color_ = Color::WHITE;
    light.direction_ = Vector3::UP;
    light.spotCutoff_ = -2.0f;
    light.inverseSpotCutoff_ = 1.0f;
    const ea::vector<LightDataForAccumulator> lights(8, light);

    LightAccumulatorContext ctx;
    ctx.maxVertexLights_ = 2;
    ctx.maxPixelLights_ = 2;
    ctx.lights_ = &lights;

    LightAccumulator accumulator;
    accumulator.ResetLights();
    accumulator.AccumulateLight(ctx, geometry, LI_AUTO, 0, 3.0f);
    accumulator.AccumulateLight(ctx, geometry, LI_AUTO, 1, 1.0f);
    accumulator.AccumulateLight(ctx, geometry, LI_AUTO, 2, 2.0f);
    accumulator.AccumulateLight(ctx, geometry, LI_AUTO, 3, 4.0f);
    CHECK(accumulator.sphericalHarmonics_.EvaluateAverage().x_ == 0.0f);

    // The light with the largest penalty goes to spherical harmonics
    accumulator.AccumulateLight(ctx, geometry, LI_AUTO, 4, 5.0f);
    CHECK(accumulator.sphericalHarmonics_.EvaluateAverage().x_ > 0.0f);
    accumulator.Cook();

    const auto pixelLights = accumulator.GetPixelLights();
    REQUIRE(pixelLights.size() == 2);
    CHECK(pixelLights[0].second == 1);
    CHECK(pixelLights[1].second == 2);

    const auto vertexLights = accumulator.GetVertexLights();
    CHECK(vertexLights[0] == 0);
    CHECK(vertexLights[1] == 3);
    CHECK(vertexLights[2] == M_MAX_UNSIGNED);

    // All important lights are per-pixel, even above the limit
    accumulator.ResetLights();
    for (unsigned i = 0; i < 3; ++i)
        accumulator.AccumulateLight(ctx, geometry, LI_IMPORTANT, i, 1.0f);
    accumulator.Cook();
    CHECK(accumulator.GetPixelLights().size() == 3);
}

TEST_CASE("Pipeline batches sort by render order, state and distance")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto cache = MakeShared<PipelineStateCache>(context);
    auto shader = MakeShared<RawShader>(context, ShaderBytecode{});

    GraphicsPipelineStateDesc desc;
    desc.vertexShader_ = shader;
    desc.pixelShader_ = shader;
    const auto firstState = cache->GetGraphicsPipelineState(desc);
    desc.depthWriteEnabled_ = !desc.depthWriteEnabled_;
    const auto secondState = cache->GetGraphicsPipelineState(desc);

    auto geometry = MakeShared<Geometry>(context);
    auto firstMaterial = MakeShared<Material>(context);
    auto secondMaterial = MakeShared<Material>(context);

    PipelineBatch first;
    first.geometry_ = geometry;
    first.material_ = firstMaterial;
    first.pipelineState_ = firstState;

    // Pipeline state is more important than material
    PipelineBatch second = first;
    first.material_ = secondMaterial;
    second.pipelineState_ = secondState;
    CHECK(PipelineBatchByState{&first} < PipelineBatchByState{&second});
    CHECK_FALSE(PipelineBatchByState{&second} < PipelineBatchByState{&first});

    // Back to front
    first.distance_ = 2.0f;
    second.distance_ = 1.0f;
    CHECK(PipelineBatchBackToFront{&first} < PipelineBatchBackToFront{&second});

    // Render order is more important than everything else
    firstMaterial->SetRenderOrder(200);
    first.material_ = firstMaterial;
    second.material_ = secondMaterial;
    CHECK(PipelineBatchByState{&second} < PipelineBatchByState{&first});
    CHECK(PipelineBatchBackToFront{&second} < PipelineBatchBackToFront{&first});
}
