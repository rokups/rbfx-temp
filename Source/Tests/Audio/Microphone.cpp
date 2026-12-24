// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "AudioTestUtils.h"

#include <Urho3D/Audio/AudioEvents.h>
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
