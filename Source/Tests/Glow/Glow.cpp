// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"
#include "../ModelUtils.h"

#include <Urho3D/Graphics/Model.h>

#if URHO3D_GLOW

#include <Urho3D/Glow/BakedLightCache.h>
#include <Urho3D/Glow/IncrementalLightBaker.h>
#include <Urho3D/Graphics/GlobalIllumination.h>
#include <Urho3D/IO/File.h>
#include <Urho3D/IO/FileSystem.h>
#include <Urho3D/Glow/LightmapCharter.h>
#include <Urho3D/Glow/BakedSceneCollector.h>
#include <Urho3D/Glow/LightmapFilter.h>
#include <Urho3D/Math/TetrahedralMesh.h>
#include <Urho3D/Glow/BakedSceneChunk.h>
#include <Urho3D/Graphics/Texture2D.h>
#include <Urho3D/RenderPipeline/ShaderConsts.h>
#include <Urho3D/Glow/LightmapUVGenerator.h>
#include <Urho3D/Graphics/Material.h>
#include <Urho3D/Resource/ResourceCache.h>
#include <Urho3D/Glow/LightTracer.h>
#include <Urho3D/Glow/RaytracerScene.h>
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

/// Add a quad to the scene. The front side of the quad looks along the given direction.
StaticModel* AddQuad(Scene* scene, const Vector3& position, const Vector3& front, const Vector2& size,
    unsigned numLods = 1, float lodOffset = 0.0f,
    const Vector2& lodCover = Vector2::ZERO)
{
    ModelVertexFormat format = Tests::GetVertexFormat();
    format.uv_[1] = TYPE_VECTOR2;

    GeometryView geometry;
    geometry.lods_.resize(numLods);
    for (unsigned lod = 0; lod < numLods; ++lod)
    {
        GeometryLODView& view = geometry.lods_[lod];
        view.primitiveType_ = TRIANGLE_LIST;
        view.vertexFormat_ = format;
        view.lodDistance_ = lod * 10.0f;
        Tests::AppendQuad(view, Vector3{0.0f, 0.0f, lod * lodOffset}, Quaternion::IDENTITY, size, Color::WHITE);
        // A second part of the last LOD, in front of the first part
        if (lod + 1 == numLods && lodCover != Vector2::ZERO)
        {
            Tests::AppendQuad(view, Vector3{0.0f, 0.0f, -1.0f}, Quaternion{180.0f, Vector3::UP}, lodCover, Color::WHITE);
        }
    }

    auto modelView = MakeShared<ModelView>(scene->GetContext());
    modelView->SetGeometries({geometry});

    Node* node = scene->CreateChild();
    node->SetPosition(position);
    node->SetRotation(Quaternion{Vector3::BACK, front});
    auto staticModel = node->CreateComponent<StaticModel>();
    staticModel->SetModel(modelView->ExportModel());
    // The default material needs the renderer, which a headless test does not have
    staticModel->SetMaterial(MakeShared<Material>(scene->GetContext()));
    staticModel->SetBakeLightmap(true);
    return staticModel;
}

SharedPtr<RaytracerScene> CreateScene(Scene* scene, const ea::vector<Component*>& geometries)
{
    BakedSceneBackground background;
    background.color_ = Color::WHITE;
    background.intensity_ = 1.0f;
    const auto backgrounds = ea::make_shared<const ea::vector<BakedSceneBackground>>(1, background);
    return CreateRaytracingScene(scene->GetContext(), geometries, 1, backgrounds);
}

/// Chart of one texel that belongs to the geometry ID 1.
LightmapChartGeometryBuffer CreateTexel(const Vector3& position, const Vector3& normal)
{
    LightmapChartGeometryBuffer geometryBuffer{0, 1};
    geometryBuffer.geometryIds_[0] = 1;
    geometryBuffer.lightMasks_[0] = M_MAX_UNSIGNED;
    geometryBuffer.positions_[0] = position;
    geometryBuffer.smoothNormals_[0] = normal;
    geometryBuffer.faceNormals_[0] = normal;
    geometryBuffer.texelRadiuses_[0] = 1.0f;
    return geometryBuffer;
}

BakedLight CreateDirectionalLight(const Vector3& direction)
{
    BakedLight light;
    light.lightType_ = LIGHT_DIRECTIONAL;
    light.lightMode_ = LM_BAKED;
    light.lightMask_ = M_MAX_UNSIGNED;
    light.color_ = Color::WHITE;
    light.direction_ = direction.Normalized();
    light.rotation_ = Quaternion{Vector3::FORWARD, light.direction_};
    return light;
}

/// Direct light of the texel. The texel is on the given geometry of the raytracer scene.
Vector3 BakeTexel(const RaytracerScene& raytracerScene, const Vector3& position, const BakedLight& light,
    unsigned raytracerGeometry = 0)
{
    DirectLightTracingSettings settings;
    settings.maxSamples_ = 1024;
    LightmapChartBakedDirect bakedDirect{1};
    BakeDirectLightForCharts(bakedDirect, CreateTexel(position, -light.direction_), raytracerScene,
        {M_MAX_UNSIGNED, raytracerGeometry}, light, settings);
    return bakedDirect.directLight_[0];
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

TEST_CASE("Light tracer skips geometry that the raytracer scene does not have")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto raytracerScene = CreateRaytracingScene(context, {}, 1, nullptr);
    const ea::vector<unsigned> mapping{M_MAX_UNSIGNED, M_MAX_UNSIGNED};

    LightmapChartGeometryBuffer geometryBuffer = CreateFlatChart();
    ea::fill(geometryBuffer.lightMasks_.begin(), geometryBuffer.lightMasks_.end(), M_MAX_UNSIGNED);
    PreprocessGeometryBuffer(geometryBuffer, *raytracerScene, mapping, {});

    BakedLight light;
    light.lightMask_ = M_MAX_UNSIGNED;
    light.lightMode_ = LM_BAKED;
    light.color_ = Color::WHITE;
    light.direction_ = Vector3::FORWARD;
    LightmapChartBakedDirect bakedDirect{16};
    BakeDirectLightForCharts(bakedDirect, geometryBuffer, *raytracerScene, mapping, light, {});
    CHECK(bakedDirect.directLight_[0] == Vector3::ZERO);
}

TEST_CASE("Soft shadow of a directional light follows the light rotation")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    // The light goes along +X, the occluder covers the half of the light disk with Z above zero
    auto occluder = AddQuad(scene, {-10.0f, 0.0f, 50.01f}, Vector3::RIGHT, {100.0f, 100.0f});

    BakedLight light = CreateDirectionalLight(Vector3::RIGHT);
    light.angle_ = 45.0f;
    light.halfAngleTan_ = 0.5f;
    const float lit = BakeTexel(*CreateScene(scene, {occluder}), Vector3::ZERO, light).x_;
    CHECK(lit > 0.3f);
    CHECK(lit < 0.7f);
}

TEST_CASE("Lightmap UV generation keeps the morphs on their vertices")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    GeometryView geometry;
    geometry.lods_.resize(2);
    for (GeometryLODView& view : geometry.lods_)
    {
        view.primitiveType_ = TRIANGLE_LIST;
        view.vertexFormat_ = Tests::GetVertexFormat();
        Tests::AppendQuad(view, Vector3::ZERO, Quaternion::IDENTITY, Vector2::ONE, Color::WHITE);
        Tests::AppendQuad(view, Vector3::ONE * 5.0f, Quaternion{90.0f, Vector3::UP}, Vector2::ONE * 3.0f, Color::WHITE);
        // The delta is equal to the position, so it identifies the vertex
        for (unsigned index : {1u, 6u})
            view.morphs_[0].push_back(ModelVertexMorph{index, view.vertices_[index].position_.ToVector3()});
    }

    auto modelView = MakeShared<ModelView>(context);
    modelView->SetGeometries({geometry});
    REQUIRE(GenerateLightmapUV(*modelView, {}));

    for (const GeometryLODView& view : modelView->GetGeometries()[0].lods_)
    {
        const ModelVertexMorphVector& morphs = view.morphs_.at(0);
        CHECK(morphs.size() >= 2);
        for (const ModelVertexMorph& morph : morphs)
            CHECK(view.vertices_[morph.index_].position_.ToVector3() == morph.positionDelta_);
    }
}

TEST_CASE("Raytracer scene rejects a lightmapped model without lightmap UV")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto quad = AddQuad(scene, Vector3::ZERO, Vector3::BACK, Vector2::ONE);
    CHECK(CreateScene(scene, {quad})->GetGeometries().size() == 1);
    // The test quad has no second UV channel in this case
    CHECK(CreateRaytracingScene(context, {quad}, 2, nullptr)->GetGeometries().empty());
}

TEST_CASE("Transparent material without an albedo image is opaque for the baker")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto quad = AddQuad(scene, Vector3::ZERO, Vector3::BACK, Vector2::ONE);

    auto texture = MakeShared<Texture2D>(context);
    texture->SetName("Textures/NoSuchImage.png");
    auto material = MakeShared<Material>(context);
    material->SetShaderParameter("MatDiffColor", Vector4(1.0f, 1.0f, 1.0f, 0.5f));
    material->SetTexture(ShaderResources::Albedo, texture);
    quad->SetMaterial(material);

    const auto raytracerScene = CreateScene(scene, {quad});
    REQUIRE(raytracerScene->GetGeometries().size() == 1);
    CHECK(raytracerScene->GetGeometries()[0].material_.opaque_);
}

TEST_CASE("Shadow ray of the baker spans the diagonal of the scene")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto floor = AddQuad(scene, Vector3::ZERO, Vector3::ONE.Normalized(), Vector2::ONE);
    // The ray must not hit the common edge of the two triangles
    auto occluder = AddQuad(scene, Vector3{10.5f, 10.0f, 9.7f}, -Vector3::ONE.Normalized(), {4.0f, 4.0f});

    const BakedLight light = CreateDirectionalLight(-Vector3::ONE);
    const Vector3 position = Vector3::ONE * 0.01f;
    CHECK(BakeTexel(*CreateScene(scene, {floor, occluder}), position, light).x_ == 0.0f);
}

TEST_CASE("Ray bias of the baker grows with the distance from the origin")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    for (const float x : {0.0f, 1000.0f})
    {
        auto scene = MakeShared<Scene>(context);
        // The texel sees the back side of the wall, so the preprocessing moves it behind the wall
        auto wall = AddQuad(scene, {x + 0.05f, 0.0f, 0.0f}, Vector3::RIGHT, Vector2::ONE);

        LightmapChartGeometryBuffer geometryBuffer = CreateTexel({x, 0.0f, 0.0f}, Vector3::FORWARD);
        PreprocessGeometryBuffer(geometryBuffer, *CreateScene(scene, {wall}), {M_MAX_UNSIGNED, 0}, {});
        const float behindWall = geometryBuffer.positions_[0].x_ - (x + 0.05f);

        // Near the origin the result does not change, far from it the bias exceeds the float precision
        if (x == 0.0f)
            CHECK(Abs(behindWall) < 0.0001f);
        else
            CHECK(behindWall > 0.01f);
    }
}

TEST_CASE("Ignored LOD levels do not reduce the light")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto quad = AddQuad(scene, {0.0f, 0.0f, 1.0f}, Vector3::BACK, {4.0f, 4.0f}, 2, 0.1f);
    auto material = MakeShared<Material>(context);
    material->SetShaderParameter("MatDiffColor", Vector4(1.0f, 1.0f, 1.0f, 0.5f));
    quad->SetMaterial(material);

    const BakedLight light = CreateDirectionalLight(Vector3::BACK);
    const Vector3 position{0.3f, 0.1f, 0.0f};
    CHECK(BakeTexel(*CreateScene(scene, {quad}), position, light).x_ == Catch::Approx(0.5f));
}

TEST_CASE("Direct-shadow-only geometry shadows light probes")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto occluder = AddQuad(scene, {0.0f, 0.0f, 1.0f}, Vector3::BACK, {4.0f, 4.0f});
    occluder->SetBakeLightmap(false);

    LightProbeCollectionForBaking collection;
    collection.worldPositions_ = {Vector3{0.3f, 0.1f, 0.0f}};
    collection.lightMasks_ = {M_MAX_UNSIGNED};
    LightProbeCollectionBakedData bakedData;
    bakedData.Resize(1);
    const BakedLight light = CreateDirectionalLight(Vector3::BACK);
    BakeDirectLightForLightProbes(bakedData, collection, *CreateScene(scene, {occluder}), light, {});
    CHECK(bakedData.sphericalHarmonics_[0].Evaluate(Vector3::FORWARD) == Vector3::ZERO);
}

TEST_CASE("LOD geometry gets indirect light in a scene without light probes")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    // A part of LOD1 covers the other part, so the covered part is dark
    {
        auto coveredScene = MakeShared<Scene>(context);
        auto covered = AddQuad(coveredScene, Vector3::ZERO, Vector3::BACK, {4.0f, 4.0f}, 2, 0.1f, {40.0f, 40.0f});
        const LightmapChartBakedDirect coverDirect{1};
        LightmapChartBakedIndirect coveredIndirect{1};
        BakeIndirectLightForCharts(coveredIndirect, {&coverDirect},
            CreateTexel({0.3f, 0.1f, 0.099f}, Vector3::BACK), TetrahedralMesh{}, LightProbeCollectionBakedData{},
            *CreateScene(coveredScene, {covered}), {M_MAX_UNSIGNED, 1}, {});
        coveredIndirect.NormalizeLight();
        CHECK(coveredIndirect.light_[0].x_ < 0.1f);
    }

    auto scene = MakeShared<Scene>(context);
    // LOD1 is behind LOD0
    auto quad = AddQuad(scene, Vector3::ZERO, Vector3::BACK, {4.0f, 4.0f}, 2, 0.1f);
    const auto raytracerScene = CreateScene(scene, {quad});

    const LightmapChartBakedDirect bakedDirect{1};
    LightmapChartBakedIndirect bakedIndirect{1};
    const LightmapChartGeometryBuffer geometryBuffer = CreateTexel({0.3f, 0.1f, 0.099f}, Vector3::BACK);
    BakeIndirectLightForCharts(bakedIndirect, {&bakedDirect}, geometryBuffer, TetrahedralMesh{},
        LightProbeCollectionBakedData{}, *raytracerScene, {M_MAX_UNSIGNED, 1}, {});
    bakedIndirect.NormalizeLight();
    CHECK(bakedIndirect.light_[0].x_ > 0.9f);
}

TEST_CASE("Light bake keeps the old probe data until the new data exists")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto fileSystem = context->GetSubsystem<FileSystem>();
    const ea::string directory = fileSystem->GetTemporaryDir() + "rbfx-glow-test/";
    REQUIRE(fileSystem->CreateDirsRecursive(directory));
    File(context, directory + "GI.bin", FILE_WRITE).WriteString("old");

    auto scene = MakeShared<Scene>(context);
    scene->CreateComponent<Octree>();
    scene->CreateComponent<GlobalIllumination>();

    LightBakingSettings settings;
    settings.incremental_.outputDirectory_ = "file://" + directory;
    DefaultBakedSceneCollector collector;
    BakedLightMemoryCache cache;
    IncrementalLightBaker baker;
    REQUIRE(baker.Initialize(settings, scene, &collector, &cache));
    CHECK(File(context, directory + "GI.bin", FILE_READ).ReadString() == "old");

    fileSystem->RemoveDir(directory, true);
}

TEST_CASE("Geometry preprocessing moves the position along the ray that hit")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    // Only the ray to +X hits, and it is not the last of the four rays
    auto wall = AddQuad(scene, {0.05f, 0.0f, 0.0f}, Vector3::RIGHT, Vector2::ONE);

    LightmapChartGeometryBuffer geometryBuffer = CreateTexel(Vector3::ZERO, Vector3::FORWARD);
    GeometryBufferPreprocessSettings settings;
    settings.constPositionBackfaceBias_ = 0.1f;
    PreprocessGeometryBuffer(geometryBuffer, *CreateScene(scene, {wall}), {M_MAX_UNSIGNED, 0}, settings);
    CHECK(geometryBuffer.positions_[0].x_ > 0.05f);
    CHECK(geometryBuffer.positions_[0].y_ == 0.0f);
    CHECK(geometryBuffer.positions_[0].z_ == 0.0f);
}

TEST_CASE("Lightmap charting gives each object its own region")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto first = AddQuad(scene, Vector3::ZERO, Vector3::BACK, Vector2::ONE);
    auto second = AddQuad(scene, Vector3::ONE, Vector3::BACK, {2.0f, 2.0f});

    const LightmapChartVector charts = GenerateLightmapCharts({first, second}, {}, 3);
    REQUIRE(charts.size() == 1);
    CHECK(charts[0].index_ == 3);
    REQUIRE(charts[0].elements_.size() == 2);
    const IntRect a = charts[0].elements_[0].region_.rectTexels_;
    const IntRect b = charts[0].elements_[1].region_.rectTexels_;
    CHECK((a.right_ <= b.left_ || b.right_ <= a.left_ || a.bottom_ <= b.top_ || b.bottom_ <= a.top_));
}

#endif
