// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "AudioTestUtils.h"

#include <Urho3D/Audio/AudioEvents.h>
#include <Urho3D/Audio/BufferedSoundStream.h>
#include <Urho3D/Audio/Microphone.h>

TEST_CASE("Audio closes the microphone of the removed device")
{
    auto context = Tests::CreateAudioContext();
    auto* audio = context->GetSubsystem<Audio>();
    audio->Close();
    REQUIRE(SDL_AudioInit("dummy") == 0); // Reset the device ids

    const StringVector names = audio->EnumerateMicrophones();
    REQUIRE_FALSE(names.empty());
    auto mic = audio->CreateMicrophone(names[0], false, 0);
    REQUIRE(mic);

    // SDL_OpenAudioDevice gives the id 2 to the device with the index 0
    audio->CloseMicrophoneForLoss(0);
    CHECK(mic->IsEnabled());
    audio->CloseMicrophoneForLoss(2);
    CHECK_FALSE(mic->IsEnabled());
}

TEST_CASE("Microphone can be released by the handler of the recording end")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto mic = MakeShared<Microphone>(context);
    WeakPtr<Microphone> weakMic(mic);
    auto receiver = MakeShared<Microphone>(context);
    bool aliveInHandler = false;
    receiver->SubscribeToEvent(mic, E_RECORDINGENDED,
        [&](VariantMap&)
    {
        mic.Reset();
        aliveInHandler = !weakMic.Expired();
    });

    weakMic->SetEnabled(true);
    weakMic->SetEnabled(false);
    CHECK(aliveInHandler);
    CHECK(weakMic.Expired());
}

TEST_CASE("Microphone sends the end of a recording")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto mic = MakeShared<Microphone>(context);
    int length = -1;
    mic->SubscribeToEvent(mic, E_RECORDINGENDED,
        [&](VariantMap& eventData) { length = eventData[RecordingEnded::P_DATALENGTH].GetInt(); });

    short data[16]{};
    mic->SetEnabled(true);
    mic->Update(reinterpret_cast<unsigned char*>(data), sizeof(data));
    mic->SetEnabled(false);
    CHECK(length == 16);
}

TEST_CASE("Microphone with a linked stream limits its buffer and keeps the newest data")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto mic = MakeShared<Microphone>(context);
    mic->SetEnabled(true);
    bool linked = false;
    SECTION("Linked") { linked = true; }
    SECTION("Not linked") {}
    if (linked)
        mic->Link(MakeShared<BufferedSoundStream>());

    ea::vector<short> data(48000, 1);
    for (unsigned i = 0; i < 61; ++i)
    {
        data.back() = static_cast<short>(i);
        mic->Update(reinterpret_cast<unsigned char*>(data.data()), data.size() * sizeof(short));
    }
    CHECK(mic->GetData().size() == 48000 * (linked ? 60 : 61));
    CHECK(mic->GetData().back() == 60);
}
