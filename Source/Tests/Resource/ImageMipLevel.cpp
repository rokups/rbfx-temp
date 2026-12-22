// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Resource/Image.h>

TEST_CASE("Next mip level of RGBA image is a truncated 2x2 average")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    for (const auto& [width, height] : {ea::pair<int, int>{8, 8}, {7, 5}, {2, 2}, {38, 20}})
    {
        auto image = MakeShared<Image>(context);
        image->SetSize(width, height, 4);
        unsigned char* data = image->GetData();
        for (int i = 0; i < width * height * 4; ++i)
            data[i] = i % 3 ? static_cast<unsigned char>((i * 2654435761u) >> 24) : 255;

        const auto mip = image->GetNextLevel();
        REQUIRE(mip->GetWidth() == width / 2);
        REQUIRE(mip->GetHeight() == height / 2);

        for (int y = 0; y < height / 2; ++y)
        {
            for (int x = 0; x < width / 2; ++x)
            {
                for (int c = 0; c < 4; ++c)
                {
                    const unsigned char* in = &data[(y * 2 * width + x * 2) * 4 + c];
                    const int expected = (in[0] + in[4] + in[width * 4] + in[width * 4 + 4]) / 4;
                    REQUIRE(mip->GetData()[(y * (width / 2) + x) * 4 + c] == expected);
                }
            }
        }
    }
}
