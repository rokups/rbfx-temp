// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Geometry.h>
#include <Urho3D/Graphics/Material.h>
#include <Urho3D/Graphics/Technique.h>
#include <Urho3D/RenderAPI/PipelineState.h>
#include <Urho3D/RenderAPI/RawShader.h>
#include <Urho3D/RenderPipeline/BatchStateCache.h>

namespace
{

/// Creates pipeline states that need no render device and counts the calls.
struct TestCallback : public BatchStateCacheCallback
{
    explicit TestCallback(Context* context)
        : cache_(MakeShared<PipelineStateCache>(context))
        , shader_(MakeShared<RawShader>(context, ShaderBytecode{}))
    {
    }

    SharedPtr<PipelineState> Create()
    {
        GraphicsPipelineStateDesc desc;
        desc.vertexShader_ = shader_;
        desc.pixelShader_ = shader_;
        return cache_->GetGraphicsPipelineState(desc);
    }

    SharedPtr<PipelineState> CreateBatchPipelineState(
        const BatchStateCreateKey&, const BatchStateCreateContext&, const PipelineStateOutputDesc&) override
    {
        ++numStates_;
        return Create();
    }

    SharedPtr<PipelineState> CreateBatchPipelineStatePlaceholder(unsigned, const PipelineStateOutputDesc&) override
    {
        ++numPlaceholders_;
        return Create();
    }

    SharedPtr<PipelineStateCache> cache_;
    SharedPtr<RawShader> shader_;
    unsigned numStates_{};
    unsigned numPlaceholders_{};
};

} // namespace

TEST_CASE("BatchStateCache removes only the entries of deleted objects")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    TestCallback callback{context};

    auto geometry = MakeShared<Geometry>(context);
    auto material = MakeShared<Material>(context);
    auto technique = MakeShared<Technique>(context);

    BatchStateCache cache;
    cache.SetOutputDesc({});

    BatchStateCreateKey key;
    key.geometry_ = geometry;
    key.material_ = material;
    key.pass_ = technique->CreatePass("base");
    const WeakPtr<PipelineState> state{cache.GetOrCreatePipelineState(key, {}, &callback)};
    REQUIRE(state);

    // Entry with live objects stays, even without use
    for (unsigned i = 0; i < 3 * PipelineStateSweepPeriod; ++i)
        cache.BeginFrame();
    CHECK_FALSE(state.Expired());
    CHECK(cache.GetPipelineState(key));

    // Entry of a deleted object is removed
    material = nullptr;
    for (unsigned i = 0; i < PipelineStateSweepPeriod; ++i)
        cache.BeginFrame();
    CHECK(state.Expired());
}

TEST_CASE("BatchStateCache does not give the state of a deleted object to a new object at the same address")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    TestCallback callback{context};

    auto geometry = MakeShared<Geometry>(context);
    auto technique = MakeShared<Technique>(context);

    BatchStateCache cache;
    cache.SetOutputDesc({});

    BatchStateCreateKey key;
    key.geometry_ = geometry;
    key.pass_ = technique->CreatePass("base");

    SharedPtr<Material> material = MakeShared<Material>(context);
    key.material_ = material;
    cache.GetOrCreatePipelineState(key, {}, &callback);
    REQUIRE(cache.GetPipelineState(key));

    material = nullptr;
    // The allocator usually reuses the address. The test is valid in both cases.
    material = MakeShared<Material>(context);
    if (material == key.material_)
    {
        CHECK_FALSE(cache.GetPipelineState(key));
        cache.GetOrCreatePipelineState(key, {}, &callback);
        CHECK(callback.numStates_ == 2);
    }
}

TEST_CASE("BatchStateCache recreates states after invalidation")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    TestCallback callback{context};

    auto geometry = MakeShared<Geometry>(context);
    auto material = MakeShared<Material>(context);
    auto technique = MakeShared<Technique>(context);

    BatchStateCache cache;
    cache.SetOutputDesc({});

    BatchStateCreateKey key;
    key.geometry_ = geometry;
    key.material_ = material;
    key.pass_ = technique->CreatePass("base");
    cache.GetOrCreatePipelineState(key, {}, &callback);
    cache.GetOrCreatePipelineState(key, {}, &callback);
    CHECK(callback.numStates_ == 1);

    // Change of the material state
    material->SetCullMode(CULL_NONE);
    CHECK_FALSE(cache.GetPipelineState(key));
    cache.GetOrCreatePipelineState(key, {}, &callback);
    CHECK(callback.numStates_ == 2);
    CHECK(cache.GetPipelineState(key));

    // The placeholder state is not valid without a render device, but the cache keeps it
    cache.GetOrCreatePlaceholderPipelineState(12, &callback);
    cache.GetOrCreatePlaceholderPipelineState(12, &callback);
    CHECK(callback.numPlaceholders_ == 1);

    // Change of the output format
    PipelineStateOutputDesc outputDesc;
    outputDesc.depthStencilFormat_ = TextureFormat::TEX_FORMAT_D32_FLOAT;
    cache.SetOutputDesc(outputDesc);
    CHECK_FALSE(cache.GetPipelineState(key));
    cache.GetOrCreatePlaceholderPipelineState(12, &callback);
    CHECK(callback.numPlaceholders_ == 2);
}
