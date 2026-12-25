// Copyright (c) 2017-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "Urho3D/Precompiled.h"

#include "Urho3D/Audio/Microphone.h"

#include "Urho3D/Core/Context.h"
#include "Urho3D/IO/Log.h"

#include "Urho3D/Audio/AudioEvents.h"
#include "Urho3D/Audio/BufferedSoundStream.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_audio.h>

namespace Urho3D
{

Microphone::Microphone(Context* ctx) : Object(ctx),
    which_(0),
    frequency_(0u),
    enabled_(false)
{

}

Microphone::~Microphone()
{
    Close();
}

void Microphone::Close()
{
    // Never call this under lock_: the callback takes lock_ under the stream lock
    SDL_DestroyAudioStream(stream_);
    stream_ = nullptr;
}

void Microphone::FlushPending()
{
    buffer_.insert(buffer_.end(), pending_.begin(), pending_.end());
    pending_.clear();
}

void Microphone::RegisterObject(Context* ctx)
{
    ctx->AddFactoryReflection<Microphone>();
}

void Microphone::CopyData(ea::vector<int16_t>& dest) const
{
    MutexLock lockHandle(lock_);

    dest = buffer_;
    if (!sendingUpdate_)
        dest.insert(dest.end(), pending_.begin(), pending_.end());
}

void Microphone::ClearData()
{
    MutexLock lockHandle(lock_);
    buffer_.clear();
    if (!sendingUpdate_)
        pending_.clear();
}

void Microphone::Init(const ea::string& name, SDL_AudioStream* stream, int bufferSize, unsigned frequency, unsigned which)
{
    {
        MutexLock lockHandle(lock_);

        name_ = name;
        stream_ = stream;
        which_ = which;
        frequency_ = frequency;
        buffer_.reserve(bufferSize);
        pending_.reserve(bufferSize);
    }

    SetEnabled(true);
}

void Microphone::SetEnabled(bool state)
{
    if (enabled_ != state)
    {
        {
            MutexLock lockHandle(lock_);

            if (state)
            {
                buffer_.clear();
                pending_.clear();
            }
            else
                FlushPending();
            enabled_ = state;
        }

        if (state)
        {
            auto& eventData = GetEventDataMap();
            eventData[RecordingStarted::P_MICROPHONE] = this;
            SendEvent(E_RECORDINGSTARTED, eventData);
        }

        // Drop the partial block of the previous recording
        if (stream_ && enabled_)
            SDL_ClearAudioStream(stream_);

        // Clear, pause and resume take SDL locks that the callback holds when it takes lock_
        if (stream_ && !(enabled_ ? SDL_ResumeAudioStreamDevice(stream_) : SDL_PauseAudioStreamDevice(stream_)))
            URHO3D_LOGERROR("Could not {} microphone {}: {}", enabled_ ? "start" : "stop", name_, SDL_GetError());
    }
}

void Microphone::Update(unsigned char* rawData, int rawDataLen)
{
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

    MutexLock lockHandle(lock_);

    unsigned sz = pending_.size();
    pending_.resize(sz + rawDataLen / sizeof(int16_t));

    auto buffPtr = pending_.data();
    memcpy(buffPtr + sz, rawData, rawDataLen);

    if (linkedStream_)
        linkedStream_->AddData(rawData, rawDataLen);

    isDirty_ = true;
    isSleeping_ = false;
}

void Microphone::CheckDirtiness()
{
    if (!enabled_)
        return;

    {
        MutexLock lockHandle(lock_);
        if (!isDirty_)
            return;

        FlushPending();
        isDirty_ = false;
    }

    // Send without lock_, so that a handler can stop or release the microphone
    auto& data = GetEventDataMap();

    data[RecordingUpdated::P_MICROPHONE] = this;
    data[RecordingUpdated::P_DATALENGTH] = (int)buffer_.size();
    data[RecordingUpdated::P_CLEARDATA] = false;
    // A handler sees only buffer_, the callback can add to pending_ at the same time
    sendingUpdate_ = true;
    SendEvent(E_RECORDINGUPDATED, data);
    sendingUpdate_ = false;

    // This is generally not done, using an event-data param as a return value. Unsure about how I feel about it.
    if (data[RecordingUpdated::P_CLEARDATA].GetBool())
    {
        MutexLock lockHandle(lock_);
        buffer_.clear();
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
