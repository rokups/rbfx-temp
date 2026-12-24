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

namespace
{

bool LoadWav(Sound* sound, unsigned short channels, unsigned short bits, unsigned dataLength, bool oddChunk = false)
{
    VectorBuffer file;
    file.SetName("test.wav");
    file.WriteFileID("RIFF");
    file.WriteUInt(0);
    file.WriteFileID("WAVE");
    file.WriteFileID("fmt ");
    file.WriteUInt(16);
    file.WriteUShort(1);
    file.WriteUShort(channels);
    file.WriteUInt(44100);
    file.WriteUInt(0);
    file.WriteUShort(0);
    file.WriteUShort(bits);
    if (oddChunk)
    {
        file.WriteFileID("junk");
        file.WriteUInt(1);
        file.WriteUShort(0); // One byte of data and the pad byte
    }
    file.WriteFileID("data");
    file.WriteUInt(dataLength);
    for (unsigned i = 0; i < 8; ++i)
        file.WriteUByte(0);
    file.Seek(0);
    return sound->Load(file);
}

} // namespace

TEST_CASE("Sound rejects a WAV file with a wrong data length")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto sound = MakeShared<Sound>(context);
    CHECK(LoadWav(sound, 1, 16, 8));
    CHECK_FALSE(LoadWav(sound, 1, 16, 9));
    CHECK_FALSE(LoadWav(sound, 1, 16, 0xfffffffe));
}

TEST_CASE("Sound rejects a loop without length")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto sound = MakeShared<Sound>(context);
    const short data[64]{};
    sound->SetData(data, sizeof(data));

    sound->SetLoop(8, 4);
    CHECK_FALSE(sound->IsLooped());
    sound->SetLoop(8, 8);
    CHECK_FALSE(sound->IsLooped());
    sound->SetLoop(8, 16);
    CHECK(sound->IsLooped());
}

TEST_CASE("Sound loads only supported WAV formats")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto sound = MakeShared<Sound>(context);
    CHECK(LoadWav(sound, 2, 8, 8, true));
    CHECK_FALSE(LoadWav(sound, 1, 24, 8));
    CHECK_FALSE(LoadWav(sound, 1, 32, 8));
    CHECK_FALSE(LoadWav(sound, 6, 16, 8));
    CHECK_FALSE(LoadWav(sound, 0, 16, 8));
}
