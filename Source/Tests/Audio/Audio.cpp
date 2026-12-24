// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "AudioTestUtils.h"

TEST_CASE("Audio mix stays inside a buffer of any length")
{
    for (const SpeakerMode mode : {SPK_MONO, SPK_STEREO, SPK_QUADROPHONIC, SPK_SURROUND_5_1})
    {
        auto context = Tests::CreateAudioContext(mode);
        auto* audio = context->GetSubsystem<Audio>();
        for (const unsigned samples : {1u, 1000u, 5000u})
        {
            const unsigned size = samples * audio->GetSampleSize() / sizeof(short);
            ea::vector<short> buffer(size + 16384, 0x1234);
            {
                MutexLock lock(audio->GetMutex());
                audio->MixOutput(buffer.data(), samples);
            }
            CHECK(ea::count(buffer.begin(), buffer.begin() + size, 0) == size);
            CHECK(ea::count(buffer.begin() + size, buffer.end(), 0x1234) == 16384);
        }
        audio->Close();
    }
}
