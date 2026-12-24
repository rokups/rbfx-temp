// Copyright (c) 2017-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "Urho3D/Precompiled.h"

#include "Urho3D/Audio/Microphone.h"

#include "Urho3D/Core/Context.h"
#include "Urho3D/IO/Log.h"

#include "Urho3D/Audio/AudioEvents.h"
#include "Urho3D/Audio/BufferedSoundStream.h"

#include <SDL.h>
#include <SDL_audio.h>

namespace Urho3D
{

/// Limit of the recorded data while a stream is linked: one minute at 48 kHz.
static const unsigned MAX_BUFFERED_SAMPLES = 48000 * 60;

Microphone::Microphone(Context* ctx) : Object(ctx),
    micID_(0),
    frequency_(0u),
    enabled_(false)
{

}

Microphone::~Microphone()
{
    if (micID_ != 0)
        SDL_CloseAudioDevice(micID_);
    micID_ = 0;
}

void Microphone::RegisterObject(Context* ctx)
{
    ctx->AddFactoryReflection<Microphone>();
}

void Microphone::CopyData(ea::vector<int16_t>& dest) const
{
    MutexLock lockHandle(lock_);

    dest.resize(buffer_.size());
    memcpy(dest.data(), buffer_.data(), buffer_.size() * sizeof(int16_t));
}

void Microphone::ClearData()
{
    MutexLock lockHandle(lock_);
    buffer_.clear();
}

void Microphone::Init(const ea::string& name, SDL_AudioDeviceID id, int bufferSize, unsigned frequency)
{
    name_ = name;
    micID_ = id;
    frequency_ = frequency;
    buffer_.reserve(bufferSize);

    SetEnabled(true);

    // The device runs until it closes, and Update() drops the data of a disabled microphone.
    // SDL_PauseAudioDevice waits for the capture callback, which waits for lock_.
    SDL_PauseAudioDevice(micID_, SDL_FALSE);
}

void Microphone::SetEnabled(bool state)
{
    if (enabled_ != state)
    {
        // An event handler can release the last reference. Keep the lock alive until it unlocks.
        SharedPtr<Microphone> self(this);
        MutexLock lockHandle(lock_);

        if (state == true)
            buffer_.clear();
        enabled_ = state;

        if (state)
        {
            auto& eventData = GetEventDataMap();
            eventData[RecordingStarted::P_MICROPHONE] = this;
            SendEvent(E_RECORDINGSTARTED, eventData);
        }

        if (!state)
        {
            auto& eventData = GetEventDataMap();
            eventData[RecordingEnded::P_MICROPHONE] = this;
            eventData[RecordingEnded::P_DATALENGTH] = (int)buffer_.size();
            eventData[RecordingEnded::P_CLEARDATA] = false;

            SendEvent(E_RECORDINGENDED, eventData);

            if (eventData[RecordingEnded::P_CLEARDATA].GetBool())
                buffer_.clear();
        }
    }
}

void Microphone::Update(unsigned char* rawData, int rawDataLen)
{
    MutexLock lockHandle(lock_);

    if (!enabled_)
        return;

    if (wakeThreshold_ != UINT_MAX)
    {
        int16_t* data = (int16_t*)rawData;
        const int sampleCt = rawDataLen / sizeof(int16_t);

        bool needsWake = false;
        for (int i = 0; i < sampleCt; ++i)
            needsWake |= abs(data[i]) > wakeThreshold_;

        if (!needsWake)
        {
            isSleeping_ = true;
            return;
        }
        isSleeping_ = false;
    }

    unsigned sz = buffer_.size();
    buffer_.resize(sz + rawDataLen / sizeof(int16_t));

    auto buffPtr = buffer_.data();
    memcpy(buffPtr + sz, rawData, rawDataLen);

    // The linked stream uses the data, so the buffer can have no reader. Drop the oldest data.
    if (linkedStream_ && buffer_.size() > MAX_BUFFERED_SAMPLES)
        buffer_.erase(buffer_.begin(), buffer_.end() - MAX_BUFFERED_SAMPLES);

    if (linkedStream_)
        linkedStream_->AddData(rawData, rawDataLen);

    isDirty_ = true;
    isSleeping_ = false;
}

void Microphone::CheckDirtiness()
{
    if (!enabled_)
        return;

    MutexLock lockHandle(lock_);

    if (isDirty_)
    {
        auto& data = GetEventDataMap();

        data[RecordingUpdated::P_MICROPHONE] = this;
        data[RecordingUpdated::P_DATALENGTH] = (int)buffer_.size();
        data[RecordingUpdated::P_CLEARDATA] = false;
        SendEvent(E_RECORDINGUPDATED, data);

        // This is generally not done, using an event-data param as a return value. Unsure about how I feel about it.
        if (data[RecordingUpdated::P_CLEARDATA].GetBool())
            buffer_.clear();

        isDirty_ = false;
    }
}

SharedPtr<BufferedSoundStream> Microphone::GetLinked() const
{
    return linkedStream_;
}

void Microphone::Link(SharedPtr<BufferedSoundStream> stream)
{
    MutexLock lockHandle(lock_);
    linkedStream_ = stream;
    if (linkedStream_)
        linkedStream_->SetFormat(GetFrequency(), true, false);
}

void Microphone::Unlink()
{
    MutexLock lockHandle(lock_);
    linkedStream_.Reset();
}

}
