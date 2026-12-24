// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "AudioTestUtils.h"

#include <Urho3D/Audio/Sound.h>
#include <Urho3D/Audio/SoundSource.h>
#include <Urho3D/Scene/Scene.h>

namespace
{

/// A source that plays a constant signal of 100 frames. The left value is 1000, the right value is 2000.
struct TestSource
{
    TestSource(Context* context, bool stereo, bool sixteenBit, bool looped)
        : audio_(context->GetSubsystem<Audio>())
        , scene_(MakeShared<Scene>(context))
        , sound_(MakeShared<Sound>(context))
    {
        ea::vector<short> wide;
        ea::vector<signed char> narrow;
        for (unsigned i = 0; i < 100; ++i)
        {
            wide.push_back(1000);
            narrow.push_back(10);
            if (stereo)
            {
                wide.push_back(2000);
                narrow.push_back(20);
            }
        }
        if (sixteenBit)
            sound_->SetData(wide.data(), wide.size() * sizeof(short));
        else
            sound_->SetData(narrow.data(), narrow.size());
        sound_->SetFormat(44100, sixteenBit, stereo);
        sound_->SetLooped(looped);
        source_ = scene_->CreateChild()->CreateComponent<SoundSource>();
    }

    /// Play and mix in one lock, so the audio thread does not advance the source.
    ea::vector<short> Mix(unsigned samples)
    {
        ea::vector<short> output(samples * audio_->GetSampleSize() / sizeof(short));
        MutexLock lock(audio_->GetMutex());
        source_->Play(sound_);
        audio_->MixOutput(output.data(), samples);
        return output;
    }

    Audio* audio_{};
    SharedPtr<Scene> scene_;
    SharedPtr<Sound> sound_;
    SoundSource* source_{};
};

} // namespace

TEST_CASE("Mono low frequency source ends without a low frequency channel")
{
    auto context = Tests::CreateAudioContext(SPK_STEREO);
    TestSource test(context, false, true, false);
    test.source_->SetLowFrequency(true);
    test.Mix(1000);
    CHECK_FALSE(test.source_->IsPlaying());
}

TEST_CASE("Time position is zero after a sound ends")
{
    auto context = Tests::CreateAudioContext();
    TestSource test(context, false, true, false);
    test.Mix(1000);
    CHECK(test.source_->GetTimePosition() == 0.0f);
}

TEST_CASE("Looped source fills each speaker mode")
{
    for (const SpeakerMode mode : {SPK_MONO, SPK_STEREO, SPK_QUADROPHONIC, SPK_SURROUND_5_1})
    {
        for (const bool interpolation : {false, true})
        {
            auto context = Tests::CreateAudioContext(mode, interpolation);
            for (const bool stereo : {false, true})
            {
                for (const bool sixteenBit : {false, true})
                {
                    CAPTURE(mode, interpolation, stereo, sixteenBit);
                    TestSource test(context, stereo, sixteenBit, true);
                    const auto output = test.Mix(3000);

                    // Each frame of a constant signal is equal, also across the loop and the fragments
                    const unsigned channels = output.size() / 3000;
                    CHECK(output[0] != 0);
                    CHECK(ea::equal(output.begin() + channels, output.end(), output.begin()));
                    CHECK(test.source_->IsPlaying());
                }
            }
            context->GetSubsystem<Audio>()->Close();
        }
    }
}

TEST_CASE("Surround volumes do not depend on interpolation")
{
    ea::vector<short> output[2];
    for (const bool interpolation : {false, true})
    {
        auto context = Tests::CreateAudioContext(SPK_SURROUND_5_1, interpolation);
        TestSource test(context, false, true, true);
        test.source_->SetPanning(-1.0f);
        output[interpolation] = test.Mix(10);
    }
    CHECK(output[0] == output[1]);
}

TEST_CASE("Stereo source writes the same center and low frequency in each path")
{
    for (const bool interpolation : {false, true})
    {
        auto context = Tests::CreateAudioContext(SPK_SURROUND_5_1, interpolation);
        for (const bool sixteenBit : {false, true})
        {
            for (const bool looped : {false, true})
            {
                CAPTURE(interpolation, sixteenBit, looped);
                TestSource test(context, true, sixteenBit, looped);
                const auto output = test.Mix(10);
                CHECK(output[2] == (output[0] + output[1]) / 2);
                CHECK(output[3] == output[2]);
            }
        }
        context->GetSubsystem<Audio>()->Close();
    }
}

TEST_CASE("Play position aligns to a whole stereo frame")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    TestSource test(context, true, true, false);
    test.source_->Play(test.sound_);
    test.source_->SetPositionAttr(2);
    CHECK(test.source_->GetPositionAttr() == 4);
}
