// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.

#include "../CommonUtils.h"

#include <Editor/Assets/ModelImporter.h>

#include <Urho3D/Graphics/Animation.h>

namespace
{

class TestModelImporter : public ModelImporter
{
public:
    using ModelImporter::ModelImporter;
    using ModelImporter::ResetRootMotion;
    using ModelImporter::ResetRootMotionInfo;
};

} // namespace

TEST_CASE("Model importer removes the linear root motion")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    // The root moves 2 units per second on X and jumps on Y. The clip does not start at zero and is not 1 second long.
    auto animation = MakeShared<Animation>(context);
    animation->SetLength(3.0f);
    animation->AddMetadata(AnimationMetadata::ParentTracks, StringVariantMap{{"Root", ""}});
    AnimationTrack* track = animation->CreateTrack("Root");
    track->channelMask_ = CHANNEL_POSITION;
    for (const Vector4& key : {Vector4{1, 5, 0, 0}, Vector4{1.5f, 6, 1, 0}, Vector4{2, 7, 2, 0}, Vector4{3, 9, 0, 0}})
        track->AddKeyFrame(AnimationKeyFrame{key.x_, Vector3{key.y_, key.z_, key.w_}});

    TestModelImporter::ResetRootMotionInfo info;
    info.positionWeight_ = Vector3::ONE;
    MakeShared<TestModelImporter>(context)->ResetRootMotion(*animation, info);

    const auto& keyFrames = animation->GetTrack(ea::string("Root"))->keyFrames_;
    REQUIRE(keyFrames.size() == 4);
    CHECK(keyFrames[0].position_.Equals({5, 0, 0}, 0.001f));
    CHECK(keyFrames[1].position_.Equals({5, 1, 0}, 0.001f));
    CHECK(keyFrames[2].position_.Equals({5, 2, 0}, 0.001f));
    CHECK(keyFrames[3].position_.Equals({5, 0, 0}, 0.001f));
}
