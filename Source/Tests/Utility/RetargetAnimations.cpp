// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.

#include "../CommonUtils.h"
#include "../ModelUtils.h"

#include <Urho3D/Utility/RetargetAnimationsTransformer.h>

TEST_CASE("Retargeting to the same model keeps the rotations")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto transformer = MakeShared<RetargetAnimationsTransformer>(context);

    RetargetAnimationTask task;
    task.sourceModel_ = Tests::CreateSkinnedQuad_Model(context)->ExportModel();
    task.targetModel_ = task.sourceModel_;
    task.sourceAnimation_ = Tests::CreateLoopedRotationAnimation(context, "", "Quad 1", Vector3::UP, 1.0f);

    const auto result = transformer->RetargetAnimation(task);
    REQUIRE(result);
    const AnimationTrack* source = task.sourceAnimation_->GetTrack(ea::string{"Quad 1"});
    const AnimationTrack* track = result->GetTrack(ea::string{"Quad 1"});
    REQUIRE(track);
    REQUIRE(track->keyFrames_.size() == source->keyFrames_.size());
    for (unsigned i = 0; i < track->keyFrames_.size(); ++i)
        CHECK(track->keyFrames_[i].rotation_.Equivalent(source->keyFrames_[i].rotation_));
}

TEST_CASE("Retargeting of a model without bones gives no tracks")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto transformer = MakeShared<RetargetAnimationsTransformer>(context);

    RetargetAnimationTask task;
    task.sourceModel_ = MakeShared<Model>(context);
    task.targetModel_ = task.sourceModel_;
    task.sourceAnimation_ = Tests::CreateLoopedRotationAnimation(context, "", "Quad 1", Vector3::UP, 1.0f);

    const auto result = transformer->RetargetAnimation(task);
    REQUIRE(result);
    CHECK(result->GetNumTracks() == 0);
}

#ifdef URHO3D_IK
TEST_CASE("IK retargeting keeps the tracks of an animation without frame rate")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto transformer = MakeShared<RetargetAnimationsTransformer>(context);

    RetargetAnimationTask task;
    task.sourceModel_ = Tests::CreateSkinnedQuad_Model(context)->ExportModel();
    task.targetModel_ = task.sourceModel_;
    task.sourceAnimation_ = Tests::CreateLoopedRotationAnimation(context, "", "Quad 1", Vector3::UP, 1.0f);
    task.ikChains_ = {{"Root", "Quad 1", "Quad 2"}};

    const auto result = transformer->RetargetAnimation(task);
    REQUIRE(result);
    const AnimationTrack* track = result->GetTrack(ea::string{"Quad 1"});
    REQUIRE(track);
    CHECK(track->keyFrames_.size() == 30);
}
#endif
