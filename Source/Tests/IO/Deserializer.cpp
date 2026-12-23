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

TEST_CASE("Deserializer rejects deeply nested variants")
{
    const auto nest = [](unsigned depth)
    {
        VectorBuffer data;
        for (unsigned i = 0; i < depth; ++i)
        {
            data.WriteVLE(1);
            data.WriteUByte(VAR_VARIANTVECTOR);
        }
        data.WriteVLE(0);
        data.Seek(0);
        return data;
    };

    auto valid = nest(10);
    CHECK(valid.ReadVariantVector().size() == 1);
    CHECK(valid.IsEof());

    auto damaged = nest(100000);
    damaged.ReadVariantVector();
    CHECK(damaged.IsEof());
    // The depth counter is restored
    damaged.Seek(damaged.GetSize() - 3);
    CHECK(damaged.ReadVariantVector().size() == 1);
}
