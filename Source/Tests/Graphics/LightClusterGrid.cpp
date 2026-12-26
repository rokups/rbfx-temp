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

/// Return the decal list of the cluster that contains the point.
ea::span<const unsigned char> GetDecalList(const LightClusterGrid& grid, const Vector3& worldPos)
{
    const IntVector3 cluster = grid.GetCluster(worldPos);
    const unsigned index = (cluster.z_ * LightClusterGrid::SizeY + cluster.y_) * LightClusterGrid::SizeX + cluster.x_;
    return {grid.GetDecalIndices().data() + index * LightClusterGrid::MaxDecalsPerCluster,
        LightClusterGrid::MaxDecalsPerCluster};
}

/// Return the transform of a random unit box that contains the point.
Matrix3x4 GetRandomDecal(RandomEngine& random, const Vector3& point)
{
    const Quaternion rotation(random.GetFloat(0.0f, 360.0f), random.GetDirectionVector3());
    // Draw the values one by one: the argument evaluation order is not defined
    float scale[3];
    float localPos[3];
    for (unsigned i = 0; i < 3; ++i)
    {
        scale[i] = Pow(10.0f, random.GetFloat(-2.0f, 1.5f));
        localPos[i] = random.GetFloat(-0.5f, 0.5f);
    }
    return {point - rotation * (Vector3(scale) * Vector3(localPos)), rotation, Vector3(scale)};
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

TEST_CASE("LightClusterGrid finds the light of every point that one of two eyes sees", "[LightClusterGrid]")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto scene = MakeShared<Scene>(context);
    const auto head = scene->CreateChild();
    head->SetPosition({3.0f, 5.0f, -7.0f});
    head->SetRotation({20.0f, 35.0f, 5.0f});

    float eyeAngle = 0.0f;
    float nearClip = 0.1f;
    SECTION("parallel eyes")
    {
    }
    SECTION("small near clip distance")
    {
        nearClip = 0.01f;
    }
    SECTION("eyes with 10 degrees between them")
    {
        eyeAngle = 10.0f;
    }
    SECTION("eyes with 120 degrees between them")
    {
        eyeAngle = 120.0f;
    }

    Camera* cameras[2]{};
    ea::array<Vector3, 2 * NUM_FRUSTUM_VERTICES> corners;
    for (unsigned eye = 0; eye < 2; ++eye)
    {
        const float side = eye == 0 ? -1.0f : 1.0f;
        const auto node = head->CreateChild();
        node->SetPosition({side * 0.0325f, 0.0f, 0.0f});
        node->SetRotation(Quaternion(side * eyeAngle * 0.5f, Vector3::UP));
        cameras[eye] = node->CreateComponent<Camera>();
        cameras[eye]->SetNearClip(nearClip);
        cameras[eye]->SetFarClip(200.0f);
        cameras[eye]->SetFov(100.0f);
        cameras[eye]->SetProjectionOffset({-side * 0.08f, 0.03f});
        const Frustum frustum = cameras[eye]->GetFrustum();
        ea::copy_n(frustum.vertices_, NUM_FRUSTUM_VERTICES, corners.begin() + eye * NUM_FRUSTUM_VERTICES);
    }

    Matrix3x4 headTransform = cameras[0]->GetEffectiveWorldTransform();
    headTransform.SetTranslation(head->GetWorldPosition());
    LightClusterGrid grid;
    grid.DefineStereo(headTransform, corners);

    RandomEngine random(1234);
    unsigned numMissed = 0;
    unsigned numOutside = 0;
    for (unsigned i = 0; i < 4000; ++i)
    {
        const Vector3 point = GetVisiblePoint(random, cameras[i % 2]);
        REQUIRE_FALSE(point.IsNaN());
        const Vector3 direction = random.GetDirectionVector3();

        ClusteredLight light;
        light.range_ = random.GetFloat(0.01f, 40.0f);
        light.position_ = point - direction * random.GetFloat(0.0f, 0.999f) * light.range_;

        // GetVisiblePoint also returns points behind the far clip distance, the GPU clips them
        if (cameras[i % 2]->GetFrustum().IsInside(point) == OUTSIDE)
            continue;

        const Vector4 p = grid.GetWorldToCluster() * Vector4(point, 1.0f);
        if (p.x_ < 0.0f || p.y_ < 0.0f || p.x_ > LightClusterGrid::SizeX * p.w_ || p.y_ > LightClusterGrid::SizeY * p.w_)
            ++numOutside;

        grid.Assign({&light, 1});
        if (GetList(grid, point)[0] != 1)
            ++numMissed;
    }
    CHECK(numOutside == 0);
    CHECK(numMissed == 0);
}

TEST_CASE("LightClusterGrid puts a very large light in all clusters", "[LightClusterGrid]")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto scene = MakeShared<Scene>(context);
    const auto node = scene->CreateChild();
    node->SetPosition({3.0f, 5.0f, -7.0f});
    node->SetRotation({20.0f, 35.0f, 5.0f});
    const auto camera = node->CreateComponent<Camera>();

    SECTION("perspective")
    {
    }
    SECTION("orthographic")
    {
        camera->SetOrthographic(true);
    }
    SECTION("orthographic with a thin depth range")
    {
        camera->SetOrthographic(true);
        camera->SetNearClip(0.1f);
        camera->SetFarClip(0.6f);
    }

    LightClusterGrid grid;
    Define(grid, camera);
    const ClusteredLight light{node->GetWorldPosition(), M_LARGE_VALUE, Vector3::FORWARD, -1.0f};
    grid.Assign({&light, 1});

    const auto& indices = grid.GetIndices();
    unsigned numMissed = 0;
    for (unsigned i = 0; i < indices.size(); i += LightClusterGrid::MaxLightsPerCluster)
    {
        if (indices[i] != 1)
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

TEST_CASE("LightClusterGrid finds the decal of every point in its box", "[LightClusterGrid]")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto scene = MakeShared<Scene>(context);
    const auto node = scene->CreateChild();
    node->SetPosition({3.0f, 5.0f, -7.0f});
    node->SetRotation({20.0f, 35.0f, 5.0f});
    Camera* cameras[2]{};
    for (Camera*& camera : cameras)
    {
        camera = node->CreateChild()->CreateComponent<Camera>();
        camera->SetNearClip(0.1f);
        camera->SetFarClip(200.0f);
    }

    LightClusterGrid grid;
    SECTION("perspective")
    {
        Define(grid, cameras[0]);
    }
    SECTION("orthographic")
    {
        for (Camera* camera : cameras)
        {
            camera->SetOrthographic(true);
            camera->SetOrthoSize(30.0f);
        }
        Define(grid, cameras[0]);
    }
    SECTION("two eyes")
    {
        ea::array<Vector3, 2 * NUM_FRUSTUM_VERTICES> corners;
        for (unsigned eye = 0; eye < 2; ++eye)
        {
            cameras[eye]->GetNode()->SetPosition({eye == 0 ? -0.0325f : 0.0325f, 0.0f, 0.0f});
            const Frustum frustum = cameras[eye]->GetFrustum();
            ea::copy_n(frustum.vertices_, NUM_FRUSTUM_VERTICES, corners.begin() + eye * NUM_FRUSTUM_VERTICES);
        }
        Matrix3x4 headTransform = cameras[0]->GetEffectiveWorldTransform();
        headTransform.SetTranslation(node->GetWorldPosition());
        grid.DefineStereo(headTransform, corners);
    }

    RandomEngine random(1234);
    unsigned numMissed = 0;
    for (unsigned i = 0; i < 4000; ++i)
    {
        Camera* camera = cameras[i % 2];
        const Vector3 point = GetVisiblePoint(random, camera);
        if (camera->GetFrustum().IsInside(point) == OUTSIDE)
            continue;

        const Matrix3x4 decal = GetRandomDecal(random, point);
        grid.AssignDecals({&decal, 1});
        if (GetDecalList(grid, point)[0] != 1)
            ++numMissed;
    }
    CHECK(numMissed == 0);
}

TEST_CASE("LightClusterGrid limits and orders the decal lists", "[LightClusterGrid]")
{
    const auto projection = Matrix4(1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, -0.1f, 0, 0, 1, 0);
    LightClusterGrid grid;
    grid.Define(Matrix3x4::IDENTITY, projection, 0.1f, 100.0f, false);

    const auto isZero = [](unsigned char value) { return value == 0; };
    const auto& indices = grid.GetDecalIndices();
    REQUIRE(indices.size() == LightClusterGrid::TextureWidth * LightClusterGrid::DecalTextureHeight * 4);

    // A thin diagonal decal is not in all clusters of its bounding box
    const Matrix3x4 thinDecal(
        {0.0f, 0.0f, 10.0f}, Quaternion(45.0f, Vector3::FORWARD), Vector3(20.0f, 0.1f, 0.1f));
    grid.AssignDecals({&thinDecal, 1});
    CHECK(GetDecalList(grid, {5.0f, 5.0f, 10.0f})[0] == 1);
    CHECK(GetDecalList(grid, {-5.0f, 5.0f, 10.0f})[0] == 0);

    // A full cluster keeps the order and drops the later decals
    ea::vector<Matrix3x4> decals(
        LightClusterGrid::MaxDecalsPerCluster + 8, Matrix3x4({0.0f, 0.0f, 10.0f}, Quaternion::IDENTITY, 1.0f));
    grid.AssignDecals(decals);
    const auto list = GetDecalList(grid, {0.0f, 0.0f, 10.0f});
    for (unsigned i = 0; i < LightClusterGrid::MaxDecalsPerCluster; ++i)
        CHECK(list[i] == i + 1);
    CHECK(grid.GetNumDroppedDecals() > 0);

    // Decals out of the view use no slots, but the limit of the view applies
    decals.assign(LightClusterGrid::MaxDecals + 3, Matrix3x4({0.0f, 0.0f, -10.0f}, Quaternion::IDENTITY, 1.0f));
    grid.AssignDecals(decals);
    CHECK(ea::all_of(indices.begin(), indices.end(), isZero));
    CHECK(grid.GetNumDroppedDecals() == 3);
}
