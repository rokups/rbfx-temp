// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/IO/MemoryBuffer.h>
#include <Urho3D/IO/VectorBuffer.h>

TEST_CASE("Deserializer rejects damaged lengths")
{
    VectorBuffer data;
    data.WriteVLE(0x0fffffff);
    data.WriteUByte(0);
    const auto rewind = [&]() -> VectorBuffer& { data.Seek(0); return data; };

    CHECK(rewind().ReadBuffer().empty());
    CHECK(rewind().ReadStringVector().empty());
    CHECK(rewind().ReadVariantVector().empty());
    CHECK(rewind().ReadVariantMap().empty());
    CHECK(rewind().ReadStringVariantMap().empty());
    CHECK(data.IsEof());

    unsigned char dest[8]{};
    MemoryBuffer memory(data.GetData(), data.GetSize());
    memory.Seek(1);
    CHECK(memory.Read(dest, M_MAX_UNSIGNED) == data.GetSize() - 1);
    data.Seek(1);
    CHECK(data.Read(dest, M_MAX_UNSIGNED) == data.GetSize() - 1);
}
