// Copyright (c) 2023-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"
#include "../ModelUtils.h"
#include "Urho3D/Resource/ResourceCache.h"

#include <Urho3D/Scene/Scene.h>
#include <Urho3D/Graphics/Model.h>
#include <Urho3D/Graphics/AnimationController.h>
#include <Urho3D/Graphics/DecalSet.h>
#include <Urho3D/Graphics/DrawableEvents.h>

TEST_CASE("AnimationController should remove animation on completion")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto scene = MakeShared<Scene>(context);
    auto node = scene->CreateChild();
    auto controller = node->CreateComponent<AnimationController>();
    AnimationParameters params(
        context->GetSubsystem<ResourceCache>()->GetResource<Animation>("Animations/SlidingDoor/Open.xml"));
    params.removeOnCompletion_ = true;
    controller->PlayNewExclusive(params, 0.0f);
    REQUIRE(1 == controller->GetNumAnimations());
    const auto length = params.GetAnimation()->GetLength();
    Tests::RunFrame(context, length + 1.0f);

    CHECK(0 == controller->GetNumAnimations());
}

TEST_CASE("AnimationController sends trigger events")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto scene = MakeShared<Scene>(context);
    auto node = scene->CreateChild();
    auto controller = node->CreateComponent<AnimationController>();

    auto animation = MakeShared<Animation>(context);
    animation->SetLength(1.0f);
    animation->AddTrigger(0.5f, false, 42);
    controller->PlayNew(AnimationParameters{animation}.Looped());

    int numTriggers = 0;
    scene->SubscribeToEvent(node, E_ANIMATIONTRIGGER,
        [&](VariantMap& eventData)
    {
        CHECK(eventData[AnimationTrigger::P_DATA].GetInt() == 42);
        ++numTriggers;
        // Handler may remove the controller
        node->RemoveComponent<AnimationController>();
    });
    Tests::RunFrame(context, 0.75f);

    CHECK(numTriggers == 1);
}

TEST_CASE("AnimationParameters keep the start bone when serialized")
{
    for (const char* startBone : {"", "Spine"})
    {
        AnimationParameters params{static_cast<Animation*>(nullptr)};
        params.StartBone(startBone);

        VectorBuffer buffer;
        params.Serialize(buffer);
        buffer.Seek(0);

        CHECK(AnimationParameters::Deserialize(nullptr, buffer).startBone_ == startBone);
    }
}

TEST_CASE("AnimationParameters survive a serialization round trip")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto animation = MakeShared<Animation>(context);
    animation->SetLength(1.0f);

    AnimationParameters params{animation};
    params.instanceIndex_ = 2;
    params.looped_ = true;
    params.removeOnCompletion_ = false;
    params.layer_ = 3;
    params.blendMode_ = ABM_ADDITIVE;
    params.startBone_ = "Spine";
    params.autoFadeOutTime_ = 0.25f;
    params.TimeRange(0.25f, 0.75f).Time(0.5f);
    params.speed_ = 2.0f;
    params.removeOnZeroWeight_ = true;
    params.weight_ = 0.5f;
    params.targetWeight_ = 0.75f;
    params.targetWeightDelay_ = 1.5f;

    VectorBuffer buffer;
    params.Serialize(buffer);
    buffer.Seek(0);

    CHECK(AnimationParameters::Deserialize(animation, buffer) == params);
}

TEST_CASE("AnimationController skips tracks of removed objects")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto scene = MakeShared<Scene>(context);
    auto node = scene->CreateChild();
    auto child = node->CreateChild("Child");
    auto controller = node->CreateComponent<AnimationController>();

    auto animation = MakeShared<Animation>(context);
    animation->SetLength(1.0f);
    AnimationTrack* track = animation->CreateTrack("Child");
    track->channelMask_ = CHANNEL_POSITION;
    track->AddKeyFrame({0.0f, Vector3::ONE});
    VariantAnimationTrack* variantTrack = animation->CreateVariantTrack("Child/@/Name");
    variantTrack->AddKeyFrame({0.0f, Variant("Child")});
    variantTrack->Commit();

    controller->PlayNew(AnimationParameters{animation}.Looped());
    Tests::RunFrame(context, 0.1f);
    CHECK(child->GetPosition() == Vector3::ONE);

    child->Remove();
    child = nullptr;
    Tests::RunFrame(context, 0.1f);
}

TEST_CASE("AnimationState does not apply outdated model tracks")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto animation = MakeShared<Animation>(context);
    animation->SetLength(1.0f);
    AnimationTrack* track = animation->CreateTrack("Bone");
    track->channelMask_ = CHANNEL_POSITION;
    track->AddKeyFrame({0.0f, Vector3::ONE});

    Bone bone;
    ModelAnimationStateTrack stateTrack;
    stateTrack.track_ = track;
    stateTrack.bone_ = &bone;

    auto state = MakeShared<AnimationState>(nullptr);
    state->Initialize(animation, "", ABM_LERP);
    state->AddModelTrack(stateTrack);
    state->OnTracksReady();
    state->Update(false, 0.0f, 1.0f);

    ea::vector<ModelAnimationOutput> output(1);
    state->CalculateModelTracks(output);
    CHECK(output[0].localToParent_.position_ == Vector3::ONE);

    // Animation change invalidates the tracks
    animation->CreateTrack("Other");
    output[0] = {};
    state->CalculateModelTracks(output);
    CHECK(output[0].localToParent_.position_ == Vector3::ZERO);
}

TEST_CASE("AnimationController stops animations when the empty list is assigned")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto scene = MakeShared<Scene>(context);
    auto node = scene->CreateChild();
    auto child = node->CreateChild("Child");
    auto controller = node->CreateComponent<AnimationController>();

    auto animation = MakeShared<Animation>(context);
    animation->SetLength(1.0f);
    AnimationTrack* track = animation->CreateTrack("Child");
    track->channelMask_ = CHANNEL_POSITION;
    track->AddKeyFrame({0.0f, Vector3::ONE});

    controller->PlayNew(AnimationParameters{animation}.Looped());
    Tests::RunFrame(context, 0.1f);

    controller->SetAttribute("Animations", VariantVector{});
    child->SetPosition(Vector3::ZERO);
    Tests::RunFrame(context, 0.1f);
    CHECK(child->GetPosition() == Vector3::ZERO);
}

TEST_CASE("Animation loaded from XML has a name hash and no old metadata")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto animation = MakeShared<Animation>(context);
    animation->AddMetadata("Old", 1);

    XMLFile xml(context);
    REQUIRE(xml.FromString("<animation name=\"Walk\" length=\"1\" />"));
    REQUIRE(animation->LoadXML(xml.GetRoot()));

    REQUIRE(animation->GetAnimationNameHash() == StringHash("Walk"));
    REQUIRE_FALSE(animation->HasMetadata());
}

TEST_CASE("Animation with missing spline tangents is saved")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto animation = MakeShared<Animation>(context);
    VariantAnimationTrack* track = animation->CreateVariantTrack("@/Position");
    track->type_ = VAR_FLOAT;
    track->interpolation_ = KeyFrameInterpolation::TangentSpline;
    track->AddKeyFrame({0.0f, 1.0f});
    track->AddKeyFrame({1.0f, 2.0f});

    VectorBuffer buffer;
    REQUIRE(animation->Save(buffer));
    buffer.Seek(0);
    auto loaded = MakeShared<Animation>(context);
    REQUIRE(loaded->Load(buffer));
    REQUIRE(loaded->GetVariantTrack(ea::string("@/Position"))->inTangents_.size() == 2);
}

TEST_CASE("Animation with a damaged keyframe count is rejected")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    VectorBuffer buffer;
    buffer.WriteFileID("UAN2");
    buffer.WriteUInt(1); // Version
    buffer.WriteString("Damaged");
    buffer.WriteFloat(1.0f); // Length
    buffer.WriteUInt(1); // Number of tracks
    buffer.WriteString("Bone");
    buffer.WriteUByte(0); // Channel mask
    buffer.WriteUInt(M_MAX_UNSIGNED); // Number of keyframes
    buffer.Seek(0);

    auto animation = MakeShared<Animation>(context);
    REQUIRE_FALSE(animation->Load(buffer));
}

TEST_CASE("DecalSet with a damaged decal count stays empty")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    VectorBuffer buffer;
    buffer.WriteBool(false); // Not skinned
    buffer.WriteVLE(100000); // Number of decals, without data for them

    auto scene = MakeShared<Scene>(context);
    auto decalSet = scene->CreateChild("Node")->CreateComponent<DecalSet>();
    decalSet->SetAttribute("Decals", buffer.GetBuffer());
    REQUIRE(decalSet->GetNumDecals() == 0);
}
