// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/IO/RWOpsWrapper.h>
#include <Urho3D/IO/VectorBuffer.h>

TEST_CASE("RWOpsWrapper round-trips data through SDL_IOStream")
{
    VectorBuffer buffer;
    RWOpsWrapper<VectorBuffer> wrapper(buffer);
    SDL_IOStream* stream = wrapper.GetRWOps();
    REQUIRE(stream);

    REQUIRE(SDL_WriteIO(stream, "rbfx", 4) == 4);
    REQUIRE(SDL_SeekIO(stream, 0, SDL_IO_SEEK_SET) == 0);

    char data[8]{};
    REQUIRE(SDL_ReadIO(stream, data, sizeof(data)) == 4);
    REQUIRE(ea::string(data) == "rbfx");
    REQUIRE(SDL_GetIOStatus(stream) == SDL_IO_STATUS_EOF);
    REQUIRE(SDL_GetIOSize(stream) == 4);
}
