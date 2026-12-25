// Copyright (c) 2008-2022 the Urho3D project.
// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "Urho3D/Precompiled.h"

#include "Urho3D/Audio/Audio.h"
#include "Urho3D/Audio/Microphone.h"
#include "Urho3D/Audio/Sound.h"
#include "Urho3D/Audio/SoundListener.h"
#include "Urho3D/Audio/SoundSource3D.h"
#include "Urho3D/Core/Context.h"
#include "Urho3D/Core/CoreEvents.h"
#include "Urho3D/Core/ProcessUtils.h"
#include "Urho3D/Core/Profiler.h"
#include "Urho3D/IO/Log.h"

#include <SDL3/SDL.h>

#include "Urho3D/DebugNew.h"

#ifdef _MSC_VER
#pragma warning(disable:6293)
#endif

namespace Urho3D
{

static const int MIN_BUFFERLENGTH = 20;
static const int MIN_MIXRATE = 11025;
static const int MAX_MIXRATE = 48000;
static const StringHash SOUND_MASTER_HASH("Master");

static void SDLCALL MicrophoneCallback(void* userdata, SDL_AudioStream* stream, int additionalAmount, int totalAmount)
{
    auto* mic = static_cast<Microphone*>(userdata);
    // Pass 500 ms blocks only: the silence gate cuts quiet pauses out of the recording if the blocks are short
    const int blockSize = static_cast<int>(mic->GetFrequency() / 2 * sizeof(int16_t));
    ea::vector<unsigned char> data;
    while (blockSize > 0 && SDL_GetAudioStreamAvailable(stream) >= blockSize)
    {
        data.resize(blockSize);
        if (SDL_GetAudioStreamData(stream, data.data(), blockSize) != blockSize)
            break;
        mic->Update(data.data(), blockSize);
    }
}

/// Return recording devices and their names. Microphone::which_ is an index into this list.
static ea::vector<ea::pair<SDL_AudioDeviceID, ea::string>> GetRecordingDevices()
{
    ea::vector<ea::pair<SDL_AudioDeviceID, ea::string>> result;
    int count = 0;
    SDL_AudioDeviceID* devices = SDL_GetAudioRecordingDevices(&count);
    if (!devices)
    {
        URHO3D_LOGERRORF("Could not enumerate microphones: %s", SDL_GetError());
        return result;
    }

    for (int i = 0; i < count; ++i)
    {
        const char* name = SDL_GetAudioDeviceName(devices[i]);
        result.emplace_back(devices[i], name ? name : "");
    }
    SDL_free(devices);
    return result;
}

static const int AUDIO_NUM_CHANNELS[] = {
    6, // Auto, just aim for 5.1
    1, // mono
    2, // stereo
    4, // quadrophonic
    6, // 5.1
};

// SM_AUTO is BAD!
static const SpeakerMode CHANNELS_TO_MODE[] = {
    SPK_AUTO, // invalid actually,
    SPK_MONO, // 1
    SPK_STEREO, // 2
    SPK_AUTO, // 3
    SPK_QUADROPHONIC, // 4
    SPK_AUTO, // 5
    SPK_SURROUND_5_1, // 6
    SPK_AUTO, // 7
    SPK_AUTO, // 8
};

static const SpeakerMode AUDIO_MODE_DOWNGRADE[] = {
    SPK_QUADROPHONIC, // Auto, it does 5.1
    SPK_MONO, // Mono can't go lower
    SPK_MONO, // stereo -> mono
    SPK_STEREO, // quad -> stereo
    SPK_QUADROPHONIC, // 5.1 -> quad
};

static const char* SPEAKER_MODE_NAMES[] = {
    "Auto",
    "Mono",
    "Stereo",
    "Quadrophonic",
    "5.1 Surround",
};

Audio::Audio(Context* context) :
    Object(context)
{
    context_->RequireSDL(SDL_INIT_AUDIO);

    // Set the master to the default value
    masterGain_[SOUND_MASTER_HASH] = 1.0f;

    // Register Audio library object factories
    RegisterAudioLibrary(context_);

    SubscribeToEvent(E_RENDERUPDATE, URHO3D_HANDLER(Audio, HandleRenderUpdate));
}

Audio::~Audio()
{
    Release();
    // SDL destroys the remaining streams on quit, so close them first
    for (const auto& weakMic : microphones_)
    {
        if (auto mic = weakMic.Lock())
            mic->Close();
    }
    context_->ReleaseSDL();
}

bool Audio::SetMode(int bufferLengthMSec, int mixRate, SpeakerMode speakerMode, bool interpolation)
{
    Release();

    bufferLengthMSec = Max(bufferLengthMSec, MIN_BUFFERLENGTH);
    mixRate = Clamp(mixRate, MIN_MIXRATE, MAX_MIXRATE);

    // SDL uses power of two audio fragments. Determine the closest match
    const int bufferSamples = mixRate * bufferLengthMSec / 1000;
    int samples = static_cast<int>(NextPowerOfTwo((unsigned)bufferSamples));
    if (Abs(samples / 2 - bufferSamples) < Abs(samples - bufferSamples))
        samples /= 2;

    if (!SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, ea::to_string(samples).c_str()))
        URHO3D_LOGWARNING("Could not set audio buffer size: {}", SDL_GetError());

    // The stream converts from the wanted format to the device format
    SDL_AudioSpec desired{SDL_AUDIO_S16, 0, mixRate};
    const auto tryOpen = [&](SpeakerMode mode)
    {
        desired.channels = AUDIO_NUM_CHANNELS[mode];
        stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &desired, AudioCallback, this);
        return stream_ != nullptr;
    };

    if (speakerMode == SPK_AUTO)
    {
        while (!tryOpen(speakerMode))
        {
            const auto nextMode = AUDIO_MODE_DOWNGRADE[speakerMode];
            if (nextMode == speakerMode)
            {
                URHO3D_LOGERROR("Could not initialize audio output: {}", SDL_GetError());
                return false;
            }
            speakerMode = nextMode;
        }
    }
    else if (!tryOpen(speakerMode))
    {
        URHO3D_LOGERROR("Could not initialize audio output for speaker mode {}: {}",
            SPEAKER_MODE_NAMES[speakerMode], SDL_GetError());
        return false;
    }

    speakerMode_ = CHANNELS_TO_MODE[desired.channels];

    sampleSize_ = sizeof(short) * AUDIO_NUM_CHANNELS[speakerMode_];
    // Guarantee a fragment size that is low enough so that Vorbis decoding buffers do not wrap
    fragmentSize_ = Min(NextPowerOfTwo((unsigned)mixRate >> 6u), (unsigned)samples);
    mixRate_ = mixRate;
    interpolation_ = interpolation;
    clipBuffer_.reset(new int[fragmentSize_ * AUDIO_NUM_CHANNELS[speakerMode_]]);

    URHO3D_LOGINFO("Set audio mode " + ea::to_string(mixRate_) + " Hz " + SPEAKER_MODE_NAMES[speakerMode_] + " " +
            (interpolation_ ? "interpolated" : ""));

    return Play();
}

bool Audio::RefreshMode()
{
    return SetMode(bufferLengthMSec_, mixRate_, speakerMode_, interpolation_);
}

void Audio::Close()
{
    Release();
}

void Audio::Update(float timeStep)
{
    for (int i = 0; i < microphones_.size(); ++i)
    {
        if (auto mic = microphones_[i].Lock())
        {
            mic->CheckDirtiness();
        }
        else
        {
            microphones_.erase_at(i);
            --i;
        }
    }

    if (playing_)
        UpdateInternal(timeStep);
}

bool Audio::Play()
{
    if (playing_)
        return true;

    if (!stream_)
    {
        URHO3D_LOGERROR("No audio mode set, can not start playback");
        return false;
    }

    if (!SDL_ResumeAudioStreamDevice(stream_))
    {
        URHO3D_LOGERROR("Could not start audio playback: {}", SDL_GetError());
        return false;
    }

    // Update sound sources before resuming playback to make sure 3D positions are up to date
    UpdateInternal(0.0f);

    playing_ = true;
    return true;
}

void Audio::Stop()
{
    playing_ = false;
}

void Audio::SetMasterGain(const ea::string& type, float gain)
{
    masterGain_[type] = Clamp(gain, 0.0f, 1.0f);

    for (auto i = soundSources_.begin(); i != soundSources_.end(); ++i)
        (*i)->UpdateMasterGain();
}

void Audio::PauseSoundType(const ea::string& type)
{
    MutexLock lock(audioMutex_);
    pausedSoundTypes_.insert(type);
}

void Audio::ResumeSoundType(const ea::string& type)
{
    MutexLock lock(audioMutex_);
    pausedSoundTypes_.erase(type);
    // Update sound sources before resuming playback to make sure 3D positions are up to date
    // Done under mutex to ensure no mixing happens before we are ready
    UpdateInternal(0.0f);
}

void Audio::ResumeAll()
{
    MutexLock lock(audioMutex_);
    pausedSoundTypes_.clear();
    UpdateInternal(0.0f);
}

void Audio::SetListener(SoundListener* listener)
{
    listener_ = listener;
}

void Audio::StopSound(Sound* sound)
{
    for (auto i = soundSources_.begin(); i != soundSources_.end(); ++i)
    {
        if ((*i)->GetSound() == sound)
            (*i)->Stop();
    }
}

float Audio::GetMasterGain(const ea::string& type) const
{
    // By definition previously unknown types return full volume
    auto findIt = masterGain_.find(type);
    if (findIt == masterGain_.end())
        return 1.0f;

    return findIt->second.GetFloat();
}

bool Audio::IsSoundTypePaused(const ea::string& type) const
{
    return pausedSoundTypes_.contains(type);
}

SoundListener* Audio::GetListener() const
{
    return listener_;
}

void Audio::AddSoundSource(SoundSource* soundSource)
{
    MutexLock lock(audioMutex_);
    soundSources_.push_back(soundSource);
}

void Audio::RemoveSoundSource(SoundSource* soundSource)
{
    auto i = soundSources_.find(soundSource);
    if (i != soundSources_.end())
    {
        MutexLock lock(audioMutex_);
        soundSources_.erase(i);
    }
}

float Audio::GetSoundSourceMasterGain(StringHash typeHash) const
{
    auto masterIt = masterGain_.find(SOUND_MASTER_HASH);

    if (!typeHash)
        return masterIt->second.GetFloat();

    auto typeIt = masterGain_.find(typeHash);

    if (typeIt == masterGain_.end() || typeIt == masterIt)
        return masterIt->second.GetFloat();

    return masterIt->second.GetFloat() * typeIt->second.GetFloat();
}

void Audio::AudioCallback(void* userdata, SDL_AudioStream* stream, int additionalAmount, int totalAmount)
{
    if (additionalAmount <= 0)
        return;

    auto* audio = static_cast<Audio*>(userdata);
    const unsigned samples = (additionalAmount + audio->sampleSize_ - 1) / audio->sampleSize_;
    audio->mixBuffer_.resize(samples * audio->sampleSize_);
    {
        MutexLock Lock(audio->GetMutex());
        audio->MixOutput(audio->mixBuffer_.data(), samples);
    }
    if (!SDL_PutAudioStreamData(stream, audio->mixBuffer_.data(), static_cast<int>(audio->mixBuffer_.size())))
        URHO3D_LOGERROR("Could not output audio: {}", SDL_GetError());
}

void Audio::MixOutput(void* dest, unsigned samples)
{
    if (!playing_ || !clipBuffer_)
    {
        memset(dest, 0, samples * (size_t)sampleSize_);
        return;
    }

    while (samples)
    {
        // If sample count exceeds the fragment (clip buffer) size, split the work
        unsigned workSamples = Min(samples, fragmentSize_);
        unsigned clipSamples = AUDIO_NUM_CHANNELS[speakerMode_] * workSamples;

        // Clear clip buffer
        int* clipPtr = clipBuffer_.get();
        memset(clipPtr, 0, clipSamples * sizeof(int));

        // Mix samples to clip buffer
        for (auto i = soundSources_.begin(); i != soundSources_.end(); ++i)
        {
            SoundSource* source = *i;

            // Check for pause if necessary
            if (!pausedSoundTypes_.empty())
            {
                if (pausedSoundTypes_.contains(source->GetSoundType()))
                    continue;
            }

            source->Mix(clipPtr, workSamples, mixRate_, speakerMode_, interpolation_);
        }
        // Copy output from clip buffer to destination
        auto* destPtr = (short*)dest;
        while (clipSamples--)
            *destPtr++ = (short)Clamp(*clipPtr++, -32768, 32767);
        samples -= workSamples;
        ((unsigned char*&)dest) += sampleSize_ * workSamples;
    }
}

void Audio::HandleRenderUpdate(StringHash eventType, VariantMap& eventData)
{
    using namespace RenderUpdate;

    Update(eventData[P_TIMESTEP].GetFloat());
}

void Audio::Release()
{
    Stop();

    if (stream_)
    {
        SDL_DestroyAudioStream(stream_);
        stream_ = nullptr;
        clipBuffer_.reset();
    }
}

void Audio::UpdateInternal(float timeStep)
{
    URHO3D_PROFILE("UpdateAudio");

    // Update in reverse order, because sound sources might remove themselves
    for (unsigned i = soundSources_.size() - 1; i < soundSources_.size(); --i)
    {
        SoundSource* source = soundSources_[i];

        // Check for pause if necessary; do not update paused sound sources
        if (!pausedSoundTypes_.empty())
        {
            if (pausedSoundTypes_.contains(source->GetSoundType()))
                continue;
        }

        source->Update(timeStep);
    }
}

StringVector Audio::EnumerateMicrophones() const
{
    StringVector ret;

    const auto devices = GetRecordingDevices();
    for (unsigned i = 0; i < devices.size(); ++i)
    {
        // also need to update "which" as this could change
        for (auto mic : microphones_)
        {
            auto ptr = mic.Lock();
            if (ptr)
            {
                if (Compare(ptr->name_, devices[i].second, false) == 0)
                    ptr->which_ = i;
            }
        }
        ret.push_back(devices[i].second);
    }

    return ret;
}

SharedPtr<Microphone> Audio::CreateMicrophone(const ea::string& name, bool forSpeechRecog, unsigned wantedFreq, unsigned silenceLevelLimit)
{
    const auto devices = GetRecordingDevices();

    // update "which"
    for (unsigned deviceIdx = 0; deviceIdx < devices.size(); ++deviceIdx)
    {
        for (auto mic : microphones_)
        {
            auto ptr = mic.Lock();
            if (ptr)
            {
                if (Compare(ptr->name_, devices[deviceIdx].second, false) == 0)
                    ptr->which_ = deviceIdx;
            }
        }
    }

    for (unsigned deviceIndex = 0; deviceIndex < devices.size(); ++deviceIndex)
    {
        const ea::string& deviceName = devices[deviceIndex].second;

        if (Compare(name, deviceName, false) == 0)
        {
            SharedPtr<Microphone> mic(new Microphone(GetContext()));

            // sequence in which to attempt acquiring a mic with a given hz.
            // For proper recording we want as good as we can get,
            // but for speech the models aren't trained for that (ie. Sphinx/PocketSphinx), need to check DeepSpeech
            // as well as size sent over network.
            static const int FREQ_COUNT = 3;
            int recordingFreq[][FREQ_COUNT] = {
                { 44100, 22050, 16000 },
                { 16000, 22050, 44100 }
            };

            int iters = wantedFreq == 0 ? FREQ_COUNT : 1;
            for (int i = 0; i < iters; ++i)
            {
                const int f = wantedFreq == 0 ? recordingFreq[forSpeechRecog][i] : wantedFreq;
                const SDL_AudioSpec recordSpec{SDL_AUDIO_S16, 1, f};

                SDL_AudioStream* stream =
                    SDL_OpenAudioDeviceStream(devices[deviceIndex].first, &recordSpec, MicrophoneCallback, mic.Get());
                if (stream)
                {
                    mic->SetWakeThreshold(silenceLevelLimit);
                    mic->Init(deviceName, stream, f / 2, f, deviceIndex);
                    microphones_.push_back(mic);
                    return mic;
                }
            }

            URHO3D_LOGERROR("Could not open access to microphone {}: {}", deviceName, SDL_GetError());
        }
    }

    return nullptr;
}

void Audio::CloseMicrophoneForLoss(unsigned which)
{
    for (auto m : microphones_)
    {
        auto mic = m.Lock();
        if (mic)
        {
            // SDL 3 removal events give the ID of the opened device
            if (mic->stream_ && SDL_GetAudioStreamDevice(mic->stream_) == which)
            {
                mic->Close();
                mic->which_ = UINT_MAX;
            }
        }
    }
}

void RegisterAudioLibrary(Context* context)
{
    Sound::RegisterObject(context);
    SoundSource::RegisterObject(context);
    SoundSource3D::RegisterObject(context);
    SoundListener::RegisterObject(context);
}

}
