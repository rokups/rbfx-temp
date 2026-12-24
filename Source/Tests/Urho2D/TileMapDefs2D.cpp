// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Urho2D/TileMapDefs2D.h>

using namespace Urho3D;

namespace
{

/// Check that a point inside each tile of a map that is not square gives the index of the tile.
void CheckTileIndexRoundTrip(Orientation2D orientation, const Vector2& pointInTile)
{
    TileMapInfo2D info{};
    info.orientation_ = orientation;
    info.width_ = 3;
    info.height_ = 7;
    info.tileWidth_ = 0.64f;
    info.tileHeight_ = 0.32f;

    for (int y = 0; y < info.height_; ++y)
    {
        for (int x = 0; x < info.width_; ++x)
        {
            const Vector2 position = info.TileIndexToPosition(x, y)
                + pointInTile * Vector2(info.tileWidth_, info.tileHeight_);
            int resultX{};
            int resultY{};
            CHECK(info.PositionToTileIndex(resultX, resultY, position));
            CHECK(resultX == x);
            CHECK(resultY == y);
        }
    }
}

} // namespace

TEST_CASE("Tile index round trip")
{
    CheckTileIndexRoundTrip(O_ORTHOGONAL, {0.5f, 0.5f});
    CheckTileIndexRoundTrip(O_ISOMETRIC, {0.5f, 0.5f});
    CheckTileIndexRoundTrip(O_STAGGERED, {0.7f, 0.25f});
    CheckTileIndexRoundTrip(O_HEXAGONAL, {0.6f, 0.4f});
}

TEST_CASE("Position left of or below the map is not a tile")
{
    TileMapInfo2D info{O_ORTHOGONAL, 2, 2, 0.32f, 0.32f};
    int x{};
    int y{};
    CHECK_FALSE(info.PositionToTileIndex(x, y, {-0.1f, 0.1f}));
    CHECK_FALSE(info.PositionToTileIndex(x, y, {0.1f, -0.1f}));
}
