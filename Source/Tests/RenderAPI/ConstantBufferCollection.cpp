// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/RenderAPI/ConstantBufferCollection.h>

TEST_CASE("ConstantBufferCollection holds a block larger than a buffer")
{
    static const unsigned largeSize = 40000;

    ConstantBufferCollection collection;
    collection.ClearAndInitialize(256);

    const auto [small, smallData] = collection.AddBlock(64);
    const auto [large, largeData] = collection.AddBlock(largeSize);
    memset(largeData, 0xff, largeSize);

    CHECK(small.index_ == 0);
    CHECK(large.index_ == 1);
    CHECK(large.offset_ == 0);
    CHECK(collection.GetBufferSize(1) >= largeSize);
    CHECK(collection.GetGPUBufferSize(1) >= largeSize);

    // The upload reads the GPU size from each CPU buffer
    for (unsigned i = 0; i < collection.GetNumBuffers(); ++i)
    {
        ByteVector gpuBuffer(collection.GetGPUBufferSize(i));
        memcpy(gpuBuffer.data(), collection.GetBufferData(i), gpuBuffer.size());
    }

    // The CPU buffer has the GPU size, so the next block fits in it. This fails also without ASan.
    CHECK(collection.AddBlock(20000).first.index_ == 1);

    // The first buffer grows when the large block is the first one
    collection.ClearAndInitialize(256);
    const auto [first, firstData] = collection.AddBlock(largeSize);
    memset(firstData, 0xff, largeSize);

    CHECK(first.index_ == 0);
    CHECK(collection.GetNumBuffers() == 1);
}
