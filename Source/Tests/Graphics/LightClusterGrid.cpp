// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Camera.h>
#include <Urho3D/Math/RandomEngine.h>
#include <Urho3D/RenderPipeline/LightClusterGrid.h>
#include <Urho3D/Scene/Scene.h>

#include <EASTL/algorithm.h>

namespace
{

/// Return the light list of the cluster that contains the point.
ea::span<const unsigned char> GetList(const LightClusterGrid& grid, const Vector3& worldPos)
{
    const IntVector3 cluster = grid.GetCluster(worldPos);
    const unsigned index = (cluster.z_ * LightClusterGrid::SizeY + cluster.y_) * LightClusterGrid::SizeX + cluster.x_;
    return {grid.GetIndices().data() + index * LightClusterGrid::MaxLightsPerCluster,
        LightClusterGrid::MaxLightsPerCluster};
}

void Define(LightClusterGrid& grid, Camera* camera)
{
    grid.Define(camera->GetView(), camera->GetProjection(), camera->GetNearClip(), camera->GetFarClip(),
        camera->IsOrthographic());
}

/// Return a random world space point that the camera sees, or that is slightly behind the far clip distance.
Vector3 GetVisiblePoint(RandomEngine& random, Camera* camera)
{
    const Matrix4& p = camera->GetProjection();
    const float zn = camera->GetNearClip();
    const float zf = camera->GetFarClip() * 1.05f;
    const float factor = random.GetFloat(0.0f, 1.0f);
    // The near clip distance of an orthographic camera is 0
    const float z = camera->IsOrthographic() ? Lerp(zn, zf, factor) : zn * Pow(zf / zn, factor);
    const float w = p.m32_ * z + p.m33_;
    const Vector3 viewPos{(random.GetFloat(-1.0f, 1.0f) * w - p.m02_ * z - p.m03_) / p.m00_,
        (random.GetFloat(-1.0f, 1.0f) * w - p.m12_ * z - p.m13_) / p.m11_, z};
    return camera->GetView().Inverse() * viewPos;
}

} // namespace

TEST_CASE("LightClusterGrid finds the light of every lit point", "[LightClusterGrid]")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto scene = MakeShared<Scene>(context);
    const auto node = scene->CreateChild();
    node->SetPosition({3.0f, 5.0f, -7.0f});
    node->SetRotation({20.0f, 35.0f, 5.0f});
    const auto camera = node->CreateComponent<Camera>();
    camera->SetNearClip(0.1f);
    camera->SetFarClip(200.0f);
    camera->SetAspectRatio(1.7f);

    SECTION("perspective")
    {
    }
    SECTION("orthographic")
    {
        camera->SetOrthographic(true);
        camera->SetOrthoSize(30.0f);
    }
    SECTION("projection offset")
    {
        camera->SetProjectionOffset({0.3f, -0.2f});
    }
    SECTION("mirrored view")
    {
        camera->SetUseReflection(true);
        camera->SetReflectionPlane(Plane(Vector3::UP, Vector3::ZERO));
    }

    LightClusterGrid grid;
    Define(grid, camera);

    RandomEngine random(1234);
    unsigned numMissed = 0;
    for (unsigned i = 0; i < 4000; ++i)
    {
        const Vector3 point = GetVisiblePoint(random, camera);
        REQUIRE_FALSE(point.IsNaN());
        const Vector3 direction = random.GetDirectionVector3();
        const float distance = random.GetFloat(0.0f, 0.999f);

        ClusteredLight light;
        light.range_ = random.GetFloat(0.01f, 40.0f);
        light.position_ = point - direction * distance * light.range_;
        if (i % 2 != 0)
        {
            const float angle = random.GetFloat(1.0f, 80.0f);
            const Vector3 side = direction.CrossProduct(random.GetDirectionVector3()).Normalized();
            light.cosCutoff_ = Cos(angle);
            light.axis_ = Quaternion(angle * random.GetFloat(0.0f, 0.999f), side) * direction;
        }

        grid.Assign({&light, 1});
        if (GetList(grid, point)[0] != 1)
            ++numMissed;
    }
    CHECK(numMissed == 0);
}

TEST_CASE("LightClusterGrid limits the light lists", "[LightClusterGrid]")
{
    const auto projection = Matrix4(1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, -0.1f, 0, 0, 1, 0);
    LightClusterGrid grid;
    grid.Define(Matrix3x4::IDENTITY, projection, 0.1f, 100.0f, false);

    const auto isZero = [](unsigned char value) { return value == 0; };
    const auto& indices = grid.GetIndices();
    REQUIRE(indices.size() == LightClusterGrid::TextureWidth * LightClusterGrid::TextureHeight * 4);

    // A small far light is in few clusters
    const ClusteredLight farLight{{0.0f, 0.0f, 90.0f}, 0.5f};
    grid.Assign({&farLight, 1});
    const auto numReferences = indices.size() - ea::count_if(indices.begin(), indices.end(), isZero);
    CHECK(numReferences > 0);
    CHECK(numReferences < 100);

    // A full cluster drops the later lights
    const ea::vector<ClusteredLight> lights(LightClusterGrid::MaxLightsPerCluster + 8, ClusteredLight{{0.0f, 0.0f, 10.0f}, 1.0f});
    grid.Assign(lights);
    const auto list = GetList(grid, {0.0f, 0.0f, 10.0f});
    for (unsigned i = 0; i < LightClusterGrid::MaxLightsPerCluster; ++i)
        CHECK(list[i] == i + 1);
    CHECK(grid.GetNumDropped() > 0);

    // No lights
    grid.Assign({});
    CHECK(ea::all_of(indices.begin(), indices.end(), isZero));
    CHECK(grid.GetNumDropped() == 0);
}
