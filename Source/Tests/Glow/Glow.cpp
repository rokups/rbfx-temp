// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#if URHO3D_GLOW

#include <Urho3D/Glow/BakedSceneCollector.h>
#include <Urho3D/Glow/LightmapFilter.h>
#include <Urho3D/Graphics/Octree.h>
#include <Urho3D/Graphics/StaticModel.h>
#include <Urho3D/Scene/Scene.h>

namespace
{

/// Flat 16x16 chart fully covered by one geometry.
LightmapChartGeometryBuffer CreateFlatChart()
{
    LightmapChartGeometryBuffer geometryBuffer{0, 16};
    for (unsigned i = 0; i < 16 * 16; ++i)
    {
        const IntVector2 location = geometryBuffer.IndexToLocation(i);
        geometryBuffer.geometryIds_[i] = 1;
        geometryBuffer.positions_[i] = Vector3(location.x_, location.y_, 0.0f) * 0.1f;
        geometryBuffer.smoothNormals_[i] = Vector3::BACK;
    }
    return geometryBuffer;
}

ea::vector<Vector3> FilterSpot(int radius)
{
    LightmapChartBakedDirect bakedDirect{16};
    bakedDirect.directLight_[8 * 16 + 8] = Vector3::ONE;

    EdgeStoppingGaussFilterParameters params;
    params.kernelRadius_ = radius;
    params.luminanceSigma_ = 10.0f;

    ea::vector<Vector3> output(16 * 16);
    FilterDirectLight(bakedDirect, output, CreateFlatChart(), params, 1);
    return output;
}

}

TEST_CASE("Light filter accepts any radius")
{
    CHECK(FilterSpot(0)[8 * 16 + 8] == Vector3::ONE);
    CHECK(FilterSpot(0)[8 * 16 + 9] == Vector3::ZERO);
    CHECK(FilterSpot(5)[8 * 16 + 9].x_ > 0.0f);
    CHECK(FilterSpot(6) == FilterSpot(5));
    CHECK(FilterSpot(-1) == FilterSpot(0));
}

TEST_CASE("Light baker collector skips a static model without a model")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    scene->CreateComponent<Octree>();
    scene->CreateChild()->CreateComponent<StaticModel>()->SetBakeLightmap(true);

    DefaultBakedSceneCollector collector;
    collector.LockScene(scene, Vector3::ONE * 128.0f);
    for (const IntVector3& chunk : collector.GetChunks())
    {
        CHECK(collector.GetUniqueGeometries(chunk).empty());
        const BoundingBox everything{-1000.0f, 1000.0f};
        CHECK(collector.GetGeometriesInBoundingBox(chunk, everything).empty());
    }
    collector.UnlockScene();
}

#endif
