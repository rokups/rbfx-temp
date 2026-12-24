// Copyright (c) 2008-2022 the Urho3D project.
// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once

#include "Urho3D/IO/File.h"

#include <SDL3/SDL_iostream.h>

namespace Urho3D
{

/// Template wrapper class for using Serializer / Deserializer or their subclasses through SDL_IOStream.
/// The stream does not close the object. Do not pass it to SDL functions that close the stream.
template <class T> class RWOpsWrapper
{
public:
    /// Construct with object reference.
    explicit RWOpsWrapper(T& object)
    {
        SDL_IOStreamInterface iface;
        SDL_INIT_INTERFACE(&iface);
        iface.size = &Size;
        iface.seek = &Seek;
        iface.read = &Read;
        iface.write = &Write;
        stream_ = SDL_OpenIO(&iface, &object);
    }

    ~RWOpsWrapper() { SDL_CloseIO(stream_); }

    RWOpsWrapper(const RWOpsWrapper&) = delete;
    RWOpsWrapper& operator=(const RWOpsWrapper&) = delete;

    /// Return the SDL stream.
    SDL_IOStream* GetRWOps() { return stream_; }

private:
    /// Return data size of the object.
    static Sint64 SDLCALL Size(void* userdata)
    {
        auto* des = dynamic_cast<Deserializer*>(static_cast<T*>(userdata));
        return des ? (Sint64)des->GetSize() : 0;
    }

    /// Seek within the object's data.
    static Sint64 SDLCALL Seek(void* userdata, Sint64 offset, SDL_IOWhence whence)
    {
        auto* des = dynamic_cast<Deserializer*>(static_cast<T*>(userdata));
        if (!des)
            return 0;

        switch (whence)
        {
        case SDL_IO_SEEK_SET:
            des->Seek((unsigned)offset);
            break;

        case SDL_IO_SEEK_CUR:
            des->Seek((unsigned)(des->GetPosition() + offset));
            break;

        case SDL_IO_SEEK_END:
            des->Seek((unsigned)(des->GetSize() + offset));
            break;

        default:
            assert(false);  // Should never reach here
            break;
        }

        return (Sint64)des->GetPosition();
    }

    /// Read from the object. Return number of bytes read.
    static size_t SDLCALL Read(void* userdata, void* ptr, size_t size, SDL_IOStatus* status)
    {
        auto* des = dynamic_cast<Deserializer*>(static_cast<T*>(userdata));
        if (!des)
        {
            *status = SDL_IO_STATUS_WRITEONLY;
            return 0;
        }

        const unsigned numBytes = des->Read(ptr, (unsigned)size);
        if (numBytes < size)
            *status = des->IsEof() ? SDL_IO_STATUS_EOF : SDL_IO_STATUS_ERROR;
        return numBytes;
    }

    /// Write to the object. Return number of bytes written.
    static size_t SDLCALL Write(void* userdata, const void* ptr, size_t size, SDL_IOStatus* status)
    {
        auto* ser = dynamic_cast<Serializer*>(static_cast<T*>(userdata));
        if (!ser)
        {
            *status = SDL_IO_STATUS_READONLY;
            return 0;
        }

        const unsigned numBytes = ser->Write(ptr, (unsigned)size);
        if (numBytes < size)
            *status = SDL_IO_STATUS_ERROR;
        return numBytes;
    }

    /// SDL stream associated with the object.
    SDL_IOStream* stream_{};
};

}
