// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once

#include "../CommonUtils.h"

#include <Urho3D/Audio/Audio.h>

#include <SDL.h>

namespace Tests
{

/// Return a context with audio open on the SDL dummy driver. A test must never reach a real device.
inline SharedPtr<Context> CreateAudioContext(SpeakerMode mode = SPK_STEREO, bool interpolation = true)
{
    auto context = GetOrCreateContext(CreateCompleteContext);
    auto* audio = context->GetSubsystem<Audio>();
    audio->Close();
    REQUIRE(SDL_AudioInit("dummy") == 0);
    REQUIRE(audio->SetMode(20, 44100, mode, interpolation));
    return context;
}

} // namespace Tests
