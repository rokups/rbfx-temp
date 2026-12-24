// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "AudioTestUtils.h"

#include <Urho3D/Audio/Sound.h>
#include <Urho3D/Audio/SoundSource.h>
#include <Urho3D/IO/VectorBuffer.h>
#include <Urho3D/Scene/Scene.h>

TEST_CASE("Sound stops its sources before it replaces the data")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto* source = scene->CreateChild()->CreateComponent<SoundSource>();
    auto sound = MakeShared<Sound>(context);
    const short data[64]{};
    sound->SetData(data, sizeof(data));

    source->Play(sound);
    REQUIRE(source->IsPlaying());
    sound->SetSize(16);
    CHECK_FALSE(source->IsPlaying());
}
