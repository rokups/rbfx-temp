// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Math/AreaAllocator.h>
#include <Urho3D/Math/TetrahedralMesh.h>

TEST_CASE("Tetrahedral mesh of a probe cube is fully connected")
{
    ea::vector<Vector3> positions;
    for (unsigned i = 0; i < 8; ++i)
        positions.emplace_back((i & 1) ? 1.0f : -1.0f, (i & 2) ? 1.0f : -1.0f, (i & 4) ? 1.0f : -1.0f);

    TetrahedralMesh mesh;
    mesh.Define(positions);

    REQUIRE(mesh.numInnerTetrahedrons_ >= 5);
    REQUIRE(mesh.tetrahedrons_.size() == mesh.numInnerTetrahedrons_ + 12);
    for (unsigned tetIndex = 0; tetIndex < mesh.tetrahedrons_.size(); ++tetIndex)
    {
        for (const unsigned neighborIndex : mesh.tetrahedrons_[tetIndex].neighbors_)
        {
            REQUIRE(neighborIndex < mesh.tetrahedrons_.size());
            CHECK(mesh.tetrahedrons_[neighborIndex].HasNeighbor(tetIndex));
        }
    }

    ea::vector<ea::pair<unsigned, unsigned>> edges;
    mesh.CollectEdges(edges);
    CHECK(edges.size() >= 18);
    for (const auto& [first, second] : edges)
        CHECK(first < second);

    ea::vector<float> values;
    for (const Vector3& position : mesh.vertices_)
        values.push_back(position.DotProduct({1.0f, 2.0f, 3.0f}));

    unsigned hint = 0;
    CHECK(mesh.Sample(values, {0.25f, -0.5f, 0.5f}, hint) == Catch::Approx(0.75f));
    CHECK(hint < mesh.numInnerTetrahedrons_);
}

TEST_CASE("Areas of the area allocator do not overlap")
{
    for (const bool fastMode : {false, true})
    {
        AreaAllocator allocator{32, 32, 128, 128, fastMode};
        ea::vector<IntRect> areas;
        for (int i = 0; i < 40; ++i)
        {
            const IntVector2 size{3 + i * 7 % 17, 3 + i * 5 % 13};
            IntVector2 position;
            if (!allocator.Allocate(size.x_, size.y_, position.x_, position.y_))
                continue;

            const IntRect area{position, position + size};
            CHECK(area.left_ >= 0);
            CHECK(area.top_ >= 0);
            CHECK(area.right_ <= allocator.GetWidth());
            CHECK(area.bottom_ <= allocator.GetHeight());
            for (const IntRect& other : areas)
            {
                const bool overlaps = area.left_ < other.right_ && other.left_ < area.right_
                    && area.top_ < other.bottom_ && other.top_ < area.bottom_;
                CHECK_FALSE(overlaps);
            }
            areas.push_back(area);
        }
        CHECK(areas.size() > 10);
    }
}
