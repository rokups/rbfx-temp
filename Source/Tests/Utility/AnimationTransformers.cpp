// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.

#include "../CommonUtils.h"
#include "../ModelUtils.h"

#include <Urho3D/Utility/CalculateAnimationVelocityTransformer.h>
#include <Urho3D/Utility/GenerateWorldSpaceTracksTransformer.h>

namespace
{

SharedPtr<Animation> CreateSlide(Context* context)
{
    return Tests::CreateLoopedTranslationAnimation(context, "", "Quad 1", Vector3::ZERO, Vector3::RIGHT, 1.0f);
}

}

TEST_CASE("Animation velocity is opposite to the movement of a grounded bone")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto transformer = MakeShared<CalculateAnimationVelocityTransformer>(context);

    CalculateAnimationVelocityTask task;
    task.model_ = Tests::CreateSkinnedQuad_Model(context)->ExportModel();
    task.animation_ = CreateSlide(context);
    task.params_.targetBones_ = {"Quad 1"};
    task.params_.sampleRate_ = 4.0f;

    const auto velocity = transformer->CalculateVelocity(task);
    REQUIRE(velocity);
    CHECK(velocity->Equals(Vector3{-4.0f / 3.0f, 0.0f, 0.0f}));
}

TEST_CASE("World space tracks follow the bone")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto transformer = MakeShared<GenerateWorldSpaceTracksTransformer>(context);

    GenerateWorldSpaceTracksTask task;
    task.model_ = Tests::CreateSkinnedQuad_Model(context)->ExportModel();
    task.sourceAnimation_ = CreateSlide(context);
    task.targetAnimation_ = MakeShared<Animation>(context);
    task.params_.bones_ = {"Quad 1"};
    task.params_.sampleRate_ = 4.0f;

    transformer->GenerateTracks(task);
    REQUIRE(task.targetAnimation_->GetNumTracks() == 1);
    const AnimationTrack& track = task.targetAnimation_->GetTracks().begin()->second;
    REQUIRE(track.keyFrames_.size() == 4);
    CHECK(track.keyFrames_[1].position_.Equals(Vector3::LEFT));
}
