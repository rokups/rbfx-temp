// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Animation.h>
#include <Urho3D/Graphics/Geometry.h>
#include <Urho3D/Graphics/Material.h>
#include <Urho3D/Graphics/Model.h>
#include <Urho3D/RenderPipeline/ShaderConsts.h>
#include <Urho3D/Graphics/ModelView.h>
#include <Urho3D/IO/File.h>
#include <Urho3D/IO/FileSystem.h>
#include <Urho3D/IO/VectorBuffer.h>
#include <Urho3D/Resource/ResourceCache.h>
#include <Urho3D/Utility/GLTFImporter.h>

namespace
{

GLTFImporterSettings GetTestSettings()
{
    GLTFImporterSettings settings;
    settings.cleanupRootNodes_ = false;
    settings.preview_.addLights_ = false;
    settings.preview_.addSkybox_ = false;
    settings.preview_.addReflectionProbe_ = false;
    settings.preview_.highRenderQuality_ = false;
    return settings;
}

/// Import glTF text from memory. Return null if the importer rejects the input.
SharedPtr<GLTFImporter> TryImportGLTF(Context* context, const ea::string& gltf, const GLTFImporterSettings& settings,
    const ea::string& outputPath = "")
{
    // The importer loads only the binary format from memory, so put the text in a GLB container.
    ea::string json = gltf;
    json.resize((json.size() + 3) / 4 * 4, ' ');

    VectorBuffer glb;
    glb.WriteUInt(0x46546C67); // "glTF"
    glb.WriteUInt(2);
    glb.WriteUInt(12 + 8 + json.size());
    glb.WriteUInt(json.size());
    glb.WriteUInt(0x4E4F534A); // "JSON"
    glb.Write(json.data(), json.size());

    auto importer = MakeShared<GLTFImporter>(context, settings);
    if (!importer->LoadFileBinary(glb.GetBuffer()) || !importer->Process(outputPath, "Test/", nullptr))
        return nullptr;
    return importer;
}

/// Import glTF text from memory. The imported resources stay in the resource cache while the importer is alive.
SharedPtr<GLTFImporter> ImportGLTF(Context* context, const ea::string& gltf, const GLTFImporterSettings& settings)
{
    auto importer = TryImportGLTF(context, gltf, settings);
    REQUIRE(importer);
    return importer;
}

/// Make glTF text with one mesh primitive. All accessors read a buffer of 36 zero bytes, which is one VEC3 triangle.
ea::string MakeTriangleGLTF(const ea::string& accessors, const ea::string& primitive)
{
    return R"({"asset":{"version":"2.0"},)"
        R"("buffers":[{"byteLength":36,"uri":"data:application/octet-stream;base64,)"
        + ea::string(48, 'A') + R"("}],)"
        R"("bufferViews":[{"buffer":0,"byteLength":36}],)"
        R"("accessors":[)" + accessors + R"(],)"
        R"("meshes":[{"primitives":[)" + primitive + R"(]}],)"
        R"("nodes":[{"mesh":0}],"scenes":[{"nodes":[0]}],"scene":0})";
}

const VariantAnimationTrack* FindVariantTrack(const Animation& animation, const ea::string& nameSuffix)
{
    for (const auto& [_, track] : animation.GetVariantTracks())
    {
        if (track.name_.ends_with(nameSuffix))
            return &track;
    }
    return nullptr;
}

ea::vector<float> ToFloats(const ea::vector<Variant>& values)
{
    ea::vector<float> result;
    for (const Variant& value : values)
        result.push_back(value.GetFloat());
    return result;
}

/// Import glTF text with the given spline sample rate. Return the key frames of the "Bone" track.
ea::vector<AnimationKeyFrame> ImportBoneKeyFrames(Context* context, const ea::string& gltf, float sampleRate)
{
    GLTFImporterSettings settings = GetTestSettings();
    settings.splineSampleRate_ = sampleRate;
    const auto importer = ImportGLTF(context, gltf, settings);

    auto cache = context->GetSubsystem<ResourceCache>();
    auto animation = cache->GetExistingResource<Animation>("Test/Animations/Move.ani");
    REQUIRE(animation);
    const AnimationTrack* track = animation->GetTrack(ea::string{"Bone"});
    REQUIRE(track);
    return track->keyFrames_;
}

} // namespace

namespace
{

/// Make a binary glTF with a BIN chunk of zero bytes.
ByteVector MakeBinaryGLTF(const ea::string& gltf, unsigned binSize)
{
    ea::string json = gltf;
    json.resize((json.size() + 3) / 4 * 4, ' ');

    VectorBuffer glb;
    glb.WriteUInt(0x46546C67); // "glTF"
    glb.WriteUInt(2);
    glb.WriteUInt(12 + 8 + json.size() + 8 + binSize);
    glb.WriteUInt(json.size());
    glb.WriteUInt(0x4E4F534A); // "JSON"
    glb.Write(json.data(), json.size());
    glb.WriteUInt(binSize);
    glb.WriteUInt(0x004E4942); // "BIN"
    for (unsigned i = 0; i < binSize; ++i)
        glb.WriteUByte(0);
    return glb.GetBuffer();
}

} // namespace

TEST_CASE("glTF importer rejects a damaged binary container")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto load = [&](const ByteVector& data)
    { return MakeShared<GLTFImporter>(context, GetTestSettings())->LoadFileBinary(data); };
    const auto makeWithBuffer = [](unsigned byteLength, unsigned binSize)
    {
        return MakeBinaryGLTF(
            Format(R"({{"asset":{{"version":"2.0"}},"buffers":[{{"byteLength":{}}}]}})", byteLength), binSize);
    };

    CHECK(load(makeWithBuffer(36, 36)));
    // The buffer is larger than the data of the BIN chunk
    CHECK_FALSE(load(makeWithBuffer(44, 36)));
    // The buffer is empty
    CHECK_FALSE(load(makeWithBuffer(0, 4)));

    // The sum of the header size and the JSON length does not fit in 32 bits
    ByteVector data = makeWithBuffer(36, 36);
    const unsigned jsonLength = 0xFFFFFFF0;
    memcpy(data.data() + 12, &jsonLength, sizeof(jsonLength));
    CHECK_FALSE(load(data));
}

TEST_CASE("glTF importer preserves handedness and cubic morph tangents")
{
    static const ea::string gltf = R"({
        "asset":{"version":"2.0"},
        "buffers":[{"byteLength":208,"uri":"data:application/octet-stream;base64,AAAAAAAAAAAAAAAAAACAPwAAAAAAAAAAAAAAAAAAgD8AAAAAAAAAAAAAAAAAAIA/AAAAAAAAAAAAAIA/AAAAAAAAAAAAAIA/AAABAAIAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAACAPwAAIEEAADBBzczMPc3MTD4AAKBBAACoQQAA8EEAAPhBmpmZPs3MzD4AACBCAAAkQg=="}],
        "bufferViews":[
            {"buffer":0,"byteOffset":0,"byteLength":36,"target":34962},
            {"buffer":0,"byteOffset":36,"byteLength":36,"target":34962},
            {"buffer":0,"byteOffset":72,"byteLength":6,"target":34963},
            {"buffer":0,"byteOffset":80,"byteLength":36},
            {"buffer":0,"byteOffset":116,"byteLength":36},
            {"buffer":0,"byteOffset":152,"byteLength":8},
            {"buffer":0,"byteOffset":160,"byteLength":48}
        ],
        "accessors":[
            {"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]},
            {"bufferView":1,"componentType":5126,"count":3,"type":"VEC3"},
            {"bufferView":2,"componentType":5123,"count":3,"type":"SCALAR"},
            {"bufferView":3,"componentType":5126,"count":3,"type":"VEC3"},
            {"bufferView":4,"componentType":5126,"count":3,"type":"VEC3"},
            {"bufferView":5,"componentType":5126,"count":2,"type":"SCALAR","min":[0],"max":[1]},
            {"bufferView":6,"componentType":5126,"count":12,"type":"SCALAR"}
        ],
        "meshes":[{"name":"Triangle","weights":[0,0],"primitives":[{
            "attributes":{"POSITION":0,"NORMAL":1},"indices":2,
            "targets":[{"POSITION":3},{"POSITION":4}]
        }]}],
        "nodes":[{"name":"Mirrored","mesh":0,"scale":[1,-1,1]}],
        "animations":[{"name":"Morph","samplers":[{
            "input":5,"output":6,"interpolation":"CUBICSPLINE"
        }],"channels":[{"sampler":0,"target":{"node":0,"path":"weights"}}]}],
        "scenes":[{"nodes":[0]}],"scene":0
    })";

    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto cache = context->GetSubsystem<ResourceCache>();
    const auto importer = ImportGLTF(context, gltf, GetTestSettings());

    auto model = cache->GetExistingResource<Model>("Test/Models/Triangle.mdl");
    REQUIRE(model);
    auto modelView = MakeShared<ModelView>(context);
    REQUIRE(modelView->ImportModel(model));
    REQUIRE(modelView->GetGeometries().size() == 1);
    REQUIRE(modelView->GetGeometries()[0].lods_.size() == 1);

    // The winding of the first triangle agrees with the vertex normal.
    const GeometryLODView& lod = modelView->GetGeometries()[0].lods_[0];
    REQUIRE(lod.indices_.size() == 3);
    const ModelVertex& v0 = lod.vertices_[lod.indices_[0]];
    const ModelVertex& v1 = lod.vertices_[lod.indices_[1]];
    const ModelVertex& v2 = lod.vertices_[lod.indices_[2]];
    const Vector3 faceNormal = (v1.GetPosition() - v0.GetPosition()).CrossProduct(v2.GetPosition() - v0.GetPosition());
    CHECK(faceNormal.DotProduct(v0.GetNormal()) > 0.0f);

    auto animation = cache->GetExistingResource<Animation>("Test/Animations/Morph.ani");
    REQUIRE(animation);
    const VariantAnimationTrack* morph0 = FindVariantTrack(*animation, "/Morphs/0");
    const VariantAnimationTrack* morph1 = FindVariantTrack(*animation, "/Morphs/1");
    REQUIRE(morph0);
    REQUIRE(morph1);
    CHECK(ToFloats(morph0->inTangents_) == ea::vector<float>{10.0f, 30.0f});
    CHECK(ToFloats(morph0->outTangents_) == ea::vector<float>{20.0f, 40.0f});
    CHECK(ToFloats(morph1->inTangents_) == ea::vector<float>{11.0f, 31.0f});
    CHECK(ToFloats(morph1->outTangents_) == ea::vector<float>{21.0f, 41.0f});
}

TEST_CASE("glTF importer saves a skinned model with a texture and an animation")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto fs = context->GetSubsystem<FileSystem>();

    // All accessors read zero bytes. The image is a 1x1 PNG.
    ea::string gltf = MakeTriangleGLTF(R"({"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"},)"
        R"({"bufferView":0,"componentType":5121,"count":3,"type":"VEC4"},)"
        R"({"bufferView":0,"componentType":5121,"normalized":true,"count":3,"type":"VEC4"},)"
        R"({"bufferView":0,"componentType":5126,"count":1,"type":"SCALAR"},)"
        R"({"bufferView":0,"componentType":5126,"count":1,"type":"VEC3"})",
        R"({"attributes":{"POSITION":0,"JOINTS_0":1,"WEIGHTS_0":2},"material":0})");
    gltf.replace(R"([{"mesh":0}],"scenes":[{"nodes":[0]}])",
        R"([{"mesh":0,"skin":0},{"name":"Bone"}],"scenes":[{"nodes":[0,1]}])");
    gltf.pop_back();
    gltf += R"(,"skins":[{"joints":[1]}],)"
        R"("animations":[{"name":"Move","samplers":[{"input":3,"output":4}],)"
        R"("channels":[{"sampler":0,"target":{"node":1,"path":"translation"}}]}],)"
        R"("images":[{"uri":"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR4nGNoaGj4DwAFhAKAjM1mJgAAAABJRU5ErkJggg=="}],)"
        R"("textures":[{"source":0}],"materials":[{"pbrMetallicRoughness":{"baseColorTexture":{"index":0}}}]})";

    const ea::string directory = fs->GetTemporaryDir() + "rbfx-test-gltf-save/";
    fs->RemoveDir(directory, true);

    const auto importer = TryImportGLTF(context, gltf, GetTestSettings(), directory);
    REQUIRE(importer);
    REQUIRE(importer->SaveResources());

    // The map also has material variants that no model uses. The importer does not save them.
    ea::unordered_set<ea::string> extensions;
    for (const auto& [_, fileName] : importer->GetSavedResources())
    {
        if (fs->FileExists(fileName))
            extensions.insert(GetExtension(fileName));
    }
    CHECK(extensions.contains(".mdl"));
    CHECK(extensions.contains(".ani"));
    CHECK(extensions.contains(".png"));
    CHECK(extensions.contains(".xml"));
    fs->RemoveDir(directory, true);
}

TEST_CASE("glTF importer scales cubic morph tangents by key frame segment duration")
{
    // Keys are 0, 0.5 and 2, so the segments are 0.5 and 1.5 seconds long.
    // Each key has in-tangents {4, 8}, values {0.25, 0.5} and out-tangents {12, 16}.
    static const ea::string gltf = R"({
        "asset":{"version":"2.0"},
        "buffers":[{"byteLength":236,"uri":"data:application/octet-stream;base64,AAAAAAAAAAAAAAAAAACAPwAAAAAAAAAAAAAAAAAAgD8AAAAAAAAAAAAAAAAAAIA/AAAAAAAAAAAAAIA/AAAAAAAAAAAAAIA/AAABAAIAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAPwAAAEAAAIBAAAAAQQAAgD4AAAA/AABAQQAAgEEAAIBAAAAAQQAAgD4AAAA/AABAQQAAgEEAAIBAAAAAQQAAgD4AAAA/AABAQQAAgEE="}],
        "bufferViews":[
            {"buffer":0,"byteOffset":0,"byteLength":36,"target":34962},
            {"buffer":0,"byteOffset":36,"byteLength":36,"target":34962},
            {"buffer":0,"byteOffset":72,"byteLength":6,"target":34963},
            {"buffer":0,"byteOffset":80,"byteLength":36},
            {"buffer":0,"byteOffset":116,"byteLength":36},
            {"buffer":0,"byteOffset":152,"byteLength":12},
            {"buffer":0,"byteOffset":164,"byteLength":72}
        ],
        "accessors":[
            {"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]},
            {"bufferView":1,"componentType":5126,"count":3,"type":"VEC3"},
            {"bufferView":2,"componentType":5123,"count":3,"type":"SCALAR"},
            {"bufferView":3,"componentType":5126,"count":3,"type":"VEC3"},
            {"bufferView":4,"componentType":5126,"count":3,"type":"VEC3"},
            {"bufferView":5,"componentType":5126,"count":3,"type":"SCALAR","min":[0],"max":[2]},
            {"bufferView":6,"componentType":5126,"count":18,"type":"SCALAR"}
        ],
        "meshes":[{"name":"Triangle","weights":[0,0],"primitives":[{
            "attributes":{"POSITION":0,"NORMAL":1},"indices":2,
            "targets":[{"POSITION":3},{"POSITION":4}]
        }]}],
        "nodes":[{"name":"Morphed","mesh":0}],
        "animations":[{"name":"Morph","samplers":[{
            "input":5,"output":6,"interpolation":"CUBICSPLINE"
        }],"channels":[{"sampler":0,"target":{"node":0,"path":"weights"}}]}],
        "scenes":[{"nodes":[0]}],"scene":0
    })";

    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto cache = context->GetSubsystem<ResourceCache>();
    const auto importer = ImportGLTF(context, gltf, GetTestSettings());

    auto animation = cache->GetExistingResource<Animation>("Test/Animations/Morph.ani");
    REQUIRE(animation);
    const VariantAnimationTrack* morph0 = FindVariantTrack(*animation, "/Morphs/0");
    const VariantAnimationTrack* morph1 = FindVariantTrack(*animation, "/Morphs/1");
    REQUIRE(morph0);
    REQUIRE(morph1);
    CHECK(ToFloats(morph0->inTangents_) == ea::vector<float>{2.0f, 2.0f, 6.0f});
    CHECK(ToFloats(morph0->outTangents_) == ea::vector<float>{6.0f, 18.0f, 18.0f});
    CHECK(ToFloats(morph1->inTangents_) == ea::vector<float>{4.0f, 4.0f, 12.0f});
    CHECK(ToFloats(morph1->outTangents_) == ea::vector<float>{8.0f, 24.0f, 24.0f});
}

TEST_CASE("glTF importer samples cubic spline bone animation")
{
    // The bone moves from 0 to 1 on X in 1 second.
    // The out-tangent of the first key is 3, so the spline at 0.5 s is at 0.875, not at 0.5.
    // The importer mirrors X to convert glTF to left-handed space, so the expected X values are negative.
    static const ea::string gltf = R"({
        "asset":{"version":"2.0"},
        "buffers":[{"byteLength":220,"uri":"data:application/octet-stream;base64,AAAAAAAAAAAAAAAAAACAPwAAAAAAAAAAAAAAAAAAgD8AAAAAAAAAAAAAAAAAAIA/AAAAAAAAAAAAAIA/AAAAAAAAAAAAAIA/AAABAAIAAAAAAAAAAAAAAAAAAAAAAIA/AAAAAAAAAAAAAAAAAACAPwAAAAAAAAAAAAAAAAAAgD8AAAAAAAAAAAAAAAAAAAAAAACAPwAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAQEAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAgD8AAAAAAAAAAAAAAAAAAAAAAAAAAA=="}],
        "bufferViews":[
            {"buffer":0,"byteOffset":0,"byteLength":36,"target":34962},
            {"buffer":0,"byteOffset":36,"byteLength":36,"target":34962},
            {"buffer":0,"byteOffset":72,"byteLength":6,"target":34963},
            {"buffer":0,"byteOffset":80,"byteLength":12,"target":34962},
            {"buffer":0,"byteOffset":92,"byteLength":48,"target":34962},
            {"buffer":0,"byteOffset":140,"byteLength":8},
            {"buffer":0,"byteOffset":148,"byteLength":72}
        ],
        "accessors":[
            {"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]},
            {"bufferView":1,"componentType":5126,"count":3,"type":"VEC3"},
            {"bufferView":2,"componentType":5123,"count":3,"type":"SCALAR"},
            {"bufferView":3,"componentType":5121,"count":3,"type":"VEC4"},
            {"bufferView":4,"componentType":5126,"count":3,"type":"VEC4"},
            {"bufferView":5,"componentType":5126,"count":2,"type":"SCALAR","min":[0],"max":[1]},
            {"bufferView":6,"componentType":5126,"count":6,"type":"VEC3"}
        ],
        "meshes":[{"name":"Triangle","primitives":[{
            "attributes":{"POSITION":0,"NORMAL":1,"JOINTS_0":3,"WEIGHTS_0":4},"indices":2
        }]}],
        "skins":[{"joints":[1]}],
        "nodes":[{"name":"Skinned","mesh":0,"skin":0},{"name":"Bone"}],
        "animations":[{"name":"Move","samplers":[{
            "input":5,"output":6,"interpolation":"CUBICSPLINE"
        }],"channels":[{"sampler":0,"target":{"node":1,"path":"translation"}}]}],
        "scenes":[{"nodes":[0,1]}],"scene":0
    })";

    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto sampled = ImportBoneKeyFrames(context, gltf, 2.0f);
    REQUIRE(sampled.size() == 3);
    CHECK(sampled[0].time_ == 0.0f);
    CHECK(sampled[1].time_ == 0.5f);
    CHECK(sampled[2].time_ == 1.0f);
    CHECK(sampled[0].position_.Equals(Vector3::ZERO));
    CHECK(sampled[1].position_.Equals(Vector3{-0.875f, 0.0f, 0.0f}));
    CHECK(sampled[2].position_.Equals(Vector3{-1.0f, 0.0f, 0.0f}));

    const auto unsampled = ImportBoneKeyFrames(context, gltf, 0.0f);
    REQUIRE(unsampled.size() == 2);
    CHECK(unsampled[0].position_.Equals(Vector3::ZERO));
    CHECK(unsampled[1].position_.Equals(Vector3{-1.0f, 0.0f, 0.0f}));
}

TEST_CASE("glTF importer samples cubic spline bone animation with a constant step")
{
    // The keys are at 0, 0.25 and 1 second. The bone stays at 0 until 0.25 s, then it moves to 1 on X.
    // All tangents are zero. The key at 0.25 s is not on the sample grid, so the importer does not keep it.
    // The importer mirrors X to convert glTF to left-handed space, so the expected X values are negative.
    static const ea::string gltf = R"({
        "asset":{"version":"2.0"},
        "buffers":[{"byteLength":260,"uri":"data:application/octet-stream;base64,AAAAAAAAAAAAAAAAAACAPwAAAAAAAAAAAAAAAAAAgD8AAAAAAAAAAAAAAAAAAIA/AAAAAAAAAAAAAIA/AAAAAAAAAAAAAIA/AAABAAIAAAAAAAAAAAAAAAAAAAAAAIA/AAAAAAAAAAAAAAAAAACAPwAAAAAAAAAAAAAAAAAAgD8AAAAAAAAAAAAAAAAAAAAAAACAPgAAgD8AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAIA/AAAAAAAAAAAAAAAAAAAAAAAAAAA="}],
        "bufferViews":[
            {"buffer":0,"byteOffset":0,"byteLength":36,"target":34962},
            {"buffer":0,"byteOffset":36,"byteLength":36,"target":34962},
            {"buffer":0,"byteOffset":72,"byteLength":6,"target":34963},
            {"buffer":0,"byteOffset":80,"byteLength":12,"target":34962},
            {"buffer":0,"byteOffset":92,"byteLength":48,"target":34962},
            {"buffer":0,"byteOffset":140,"byteLength":12},
            {"buffer":0,"byteOffset":152,"byteLength":108}
        ],
        "accessors":[
            {"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]},
            {"bufferView":1,"componentType":5126,"count":3,"type":"VEC3"},
            {"bufferView":2,"componentType":5123,"count":3,"type":"SCALAR"},
            {"bufferView":3,"componentType":5121,"count":3,"type":"VEC4"},
            {"bufferView":4,"componentType":5126,"count":3,"type":"VEC4"},
            {"bufferView":5,"componentType":5126,"count":3,"type":"SCALAR","min":[0],"max":[1]},
            {"bufferView":6,"componentType":5126,"count":9,"type":"VEC3"}
        ],
        "meshes":[{"name":"Triangle","primitives":[{
            "attributes":{"POSITION":0,"NORMAL":1,"JOINTS_0":3,"WEIGHTS_0":4},"indices":2
        }]}],
        "skins":[{"joints":[1]}],
        "nodes":[{"name":"Skinned","mesh":0,"skin":0},{"name":"Bone"}],
        "animations":[{"name":"Move","samplers":[{
            "input":5,"output":6,"interpolation":"CUBICSPLINE"
        }],"channels":[{"sampler":0,"target":{"node":1,"path":"translation"}}]}],
        "scenes":[{"nodes":[0,1]}],"scene":0
    })";

    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    // The second segment starts at 0.25 s and is 0.75 s long, so 0.5 s is at one third of it.
    const auto sampled = ImportBoneKeyFrames(context, gltf, 2.0f);
    REQUIRE(sampled.size() == 3);
    CHECK(sampled[0].time_ == 0.0f);
    CHECK(sampled[1].time_ == 0.5f);
    CHECK(sampled[2].time_ == 1.0f);
    CHECK(sampled[0].position_.Equals(Vector3::ZERO));
    CHECK(sampled[1].position_.Equals(Vector3{-7.0f / 27.0f, 0.0f, 0.0f}));
    CHECK(sampled[2].position_.Equals(Vector3{-1.0f, 0.0f, 0.0f}));

    const float sampleRate = 30.0f;
    const auto dense = ImportBoneKeyFrames(context, gltf, sampleRate);
    REQUIRE(dense.size() == 31);
    for (unsigned i = 1; i < dense.size(); ++i)
        CHECK(Equals(dense[i].time_ - dense[i - 1].time_, 1.0f / sampleRate, M_LARGE_EPSILON));
    CHECK(dense.back().time_ == 1.0f);
    CHECK(dense.back().position_.Equals(Vector3{-1.0f, 0.0f, 0.0f}));
}

TEST_CASE("glTF importer rejects invalid vertex attributes")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const ea::string position = R"({"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"})";
    const ea::string shortPosition = R"({"bufferView":0,"componentType":5126,"count":1,"type":"VEC3"})";
    const auto import = [&](const ea::string& accessors, const ea::string& primitive)
    { return TryImportGLTF(context, MakeTriangleGLTF(accessors, primitive), GetTestSettings()); };

    CHECK(import(position, R"({"attributes":{"POSITION":0}})"));
    CHECK_FALSE(import(shortPosition + "," + position, R"({"attributes":{"NORMAL":0,"POSITION":1}})"));
    CHECK_FALSE(import(position, R"({"attributes":{"POSITION":7}})"));
}

TEST_CASE("glTF importer rejects data outside of the buffer")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto import = [&](const ea::string& accessors)
    { return TryImportGLTF(context, MakeTriangleGLTF(accessors, R"({"attributes":{"POSITION":0}})"), GetTestSettings()); };

    // The count is too large
    CHECK_FALSE(import(R"({"bufferView":0,"componentType":5126,"count":4,"type":"VEC3"})"));
    // The offset is too large
    CHECK_FALSE(import(R"({"bufferView":0,"byteOffset":12,"componentType":5126,"count":3,"type":"VEC3"})"));
    // The offset does not fit in 32 bits
    CHECK_FALSE(import(R"({"bufferView":0,"byteOffset":4294967296,"componentType":5126,"count":3,"type":"VEC3"})"));
    // The accessor has no data and the count is huge
    CHECK_FALSE(import(R"({"componentType":5126,"count":4000000000,"type":"VEC3"})"));

    // A vertex index is out of range
    const ea::string accessors = R"({"bufferView":0,"componentType":5126,"count":0,"type":"VEC3"},)"
        R"({"bufferView":0,"componentType":5123,"count":3,"type":"SCALAR"})";
    const ea::string primitive = R"({"attributes":{"POSITION":0},"indices":1})";
    CHECK_FALSE(TryImportGLTF(context, MakeTriangleGLTF(accessors, primitive), GetTestSettings()));
}

TEST_CASE("glTF importer rejects sparse indices outside of the accessor")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    // The base values are zero. The sparse index is 0 and the accessor has no elements.
    const ea::string accessors =
        R"({"componentType":5126,"count":0,"type":"VEC3","sparse":{"count":1,)"
        R"("indices":{"bufferView":0,"componentType":5123},"values":{"bufferView":0}}})";
    CHECK_FALSE(TryImportGLTF(
        context, MakeTriangleGLTF(accessors, R"({"attributes":{"POSITION":0}})"), GetTestSettings()));
}

TEST_CASE("glTF importer reports a failed save")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto fs = context->GetSubsystem<FileSystem>();
    const ea::string accessors = R"({"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"})";
    const ea::string gltf = MakeTriangleGLTF(accessors, R"({"attributes":{"POSITION":0}})");

    // A file is in the place of the output directory, so no resource can be saved
    const ea::string blocker = fs->GetTemporaryDir() + "rbfx-test-gltf-blocker";
    REQUIRE(File{context, blocker, FILE_WRITE}.IsOpen());

    const auto importer = TryImportGLTF(context, gltf, GetTestSettings(), blocker + "/");
    REQUIRE(importer);
    CHECK_FALSE(importer->SaveResources());
    fs->Delete(blocker);
}

TEST_CASE("glTF importer rejects a cycle in the node graph")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    static const ea::string gltf = R"({"asset":{"version":"2.0"},)"
        R"("nodes":[{"name":"Root"},{"name":"A","children":[2]},{"name":"B","children":[1]}],)"
        R"("scenes":[{"nodes":[0]}],"scene":0})";
    CHECK_FALSE(TryImportGLTF(context, gltf, GetTestSettings()));
}

TEST_CASE("glTF importer closes a line loop to the first index")
{
    // The buffer has three zero positions and the indices 1, 2, 0.
    const ea::string gltf = R"({"asset":{"version":"2.0"},)"
        R"("buffers":[{"byteLength":42,"uri":"data:application/octet-stream;base64,)" + ea::string(48, 'A')
        + R"(AQACAAAA"}],)"
        R"("bufferViews":[{"buffer":0,"byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":6}],)"
        R"("accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"},)"
        R"({"bufferView":1,"componentType":5123,"count":3,"type":"SCALAR"}],)"
        R"("meshes":[{"name":"Loop","primitives":[{"attributes":{"POSITION":0},"indices":1,"mode":2}]}],)"
        R"("nodes":[{"mesh":0}],"scenes":[{"nodes":[0]}],"scene":0})";

    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto cache = context->GetSubsystem<ResourceCache>();
    const auto importer = ImportGLTF(context, gltf, GetTestSettings());

    auto model = cache->GetExistingResource<Model>("Test/Models/Loop.mdl");
    REQUIRE(model);
    auto modelView = MakeShared<ModelView>(context);
    REQUIRE(modelView->ImportModel(model));

    const auto& indices = modelView->GetGeometries()[0].lods_[0].indices_;
    REQUIRE(indices.size() == 4);
    CHECK(indices.back() == indices.front());
}

TEST_CASE("glTF importer merges an animation with sparse accessors")
{
    // The buffer has the key times 0 and 1, the sparse index 1 and the sparse value (1, 0, 0).
    static const ea::string animation = R"({"asset":{"version":"2.0"},)"
        R"("buffers":[{"byteLength":24,"uri":"data:application/octet-stream;base64,AAAAAAAAgD8BAAAAAACAPwAAAAAAAAAA"}],)"
        R"("bufferViews":[{"buffer":0,"byteLength":8},{"buffer":0,"byteOffset":8,"byteLength":2},)"
        R"({"buffer":0,"byteOffset":12,"byteLength":12}],)"
        R"("accessors":[{"bufferView":0,"componentType":5126,"count":2,"type":"SCALAR","min":[0],"max":[1]},)"
        R"({"componentType":5126,"count":2,"type":"VEC3","sparse":{"count":1,)"
        R"("indices":{"bufferView":1,"componentType":5123},"values":{"bufferView":2}}}],)"
        R"("nodes":[{"name":"Bone"}],)"
        R"("animations":[{"samplers":[{"input":0,"output":1}],)"
        R"("channels":[{"sampler":0,"target":{"node":0,"path":"translation"}}]}]})";

    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto cache = context->GetSubsystem<ResourceCache>();
    auto fs = context->GetSubsystem<FileSystem>();

    ea::string primary = MakeTriangleGLTF(
        R"({"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"})", R"({"attributes":{"POSITION":0}})");
    primary.replace(R"([{"mesh":0}],"scenes":[{"nodes":[0]}])",
        R"([{"mesh":0},{"name":"Bone"}],"scenes":[{"nodes":[0,1]}])");

    const ea::string primaryFile = fs->GetTemporaryDir() + "rbfx-test-gltf-primary.gltf";
    const ea::string animationFile = fs->GetTemporaryDir() + "rbfx-test-gltf-animation.gltf";
    for (const auto& [fileName, text] : {ea::make_pair(primaryFile, primary), ea::make_pair(animationFile, animation)})
    {
        File file{context, fileName, FILE_WRITE};
        REQUIRE(file.Write(text.data(), text.size()) == text.size());
    }

    auto importer = MakeShared<GLTFImporter>(context, GetTestSettings());
    REQUIRE(importer->LoadFile(primaryFile));
    REQUIRE(importer->MergeFile(animationFile, "Move"));
    REQUIRE(importer->Process("", "Test/", nullptr));
    fs->Delete(primaryFile);
    fs->Delete(animationFile);

    auto result = cache->GetExistingResource<Animation>("Test/Animations/Move.ani");
    REQUIRE(result);
    const VariantAnimationTrack* track = FindVariantTrack(*result, "Position");
    REQUIRE(track);
    REQUIRE(track->keyFrames_.size() == 2);
    // The importer mirrors X to convert glTF to left-handed space.
    CHECK(track->keyFrames_[0].value_.GetVector3().Equals(Vector3::ZERO));
    CHECK(track->keyFrames_[1].value_.GetVector3().Equals(Vector3{-1.0f, 0.0f, 0.0f}));
}

TEST_CASE("glTF importer keeps occlusion out of a material without occlusion")
{
    static const ea::string image = R"({"uri":"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR4nGNoaGj4DwAFhAKAjM1mJgAAAABJRU5ErkJggg=="})";
    ea::string gltf = MakeTriangleGLTF(R"({"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"})",
        R"({"attributes":{"POSITION":0},"material":0},{"attributes":{"POSITION":0},"material":1})");
    gltf.pop_back();
    gltf += R"(,"images":[)" + image + "," + image + R"(],"textures":[{"source":0},{"source":1}],)"
        R"("materials":[)"
        R"({"name":"Plain","pbrMetallicRoughness":{"metallicRoughnessTexture":{"index":0}}},)"
        R"({"name":"Occluded","pbrMetallicRoughness":{"metallicRoughnessTexture":{"index":0}},)"
        R"("occlusionTexture":{"index":1}}]})";

    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto cache = context->GetSubsystem<ResourceCache>();
    const auto importer = ImportGLTF(context, gltf, GetTestSettings());

    auto plain = cache->GetExistingResource<Material>("Test/Materials/Plain_Lit.xml");
    auto occluded = cache->GetExistingResource<Material>("Test/Materials/Occluded_Lit.xml");
    REQUIRE(plain);
    REQUIRE(occluded);
    CHECK(plain->GetTexture(ShaderResources::Properties) != occluded->GetTexture(ShaderResources::Properties));
}

TEST_CASE("glTF importer accepts upper-case file extensions")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto fs = context->GetSubsystem<FileSystem>();

    const ea::string gltfFile = fs->GetTemporaryDir() + "rbfx-test-gltf-upper.GLTF";
    const ea::string imageFile = fs->GetTemporaryDir() + "rbfx-test-gltf-upper.PNG";
    const ea::string gltf = R"({"asset":{"version":"2.0"},)"
        R"("images":[{"uri":"rbfx-test-gltf-upper.PNG"}],"textures":[{"source":0}]})";
    REQUIRE(File{context, gltfFile, FILE_WRITE}.Write(gltf.data(), gltf.size()) == gltf.size());
    // The importer copies the image bytes and does not decode them
    REQUIRE(File{context, imageFile, FILE_WRITE}.Write("image", 5) == 5);

    auto importer = MakeShared<GLTFImporter>(context, GetTestSettings());
    CHECK(importer->LoadFile(gltfFile));
    CHECK(importer->Process("", "Test/", nullptr));
    fs->Delete(gltfFile);
    fs->Delete(imageFile);
}

TEST_CASE("glTF importer skips a texture without an image source")
{
    ea::string gltf = MakeTriangleGLTF(R"({"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"})",
        R"({"attributes":{"POSITION":0},"material":0})");
    gltf.pop_back();
    gltf += R"(,"textures":[{}],"materials":[{"name":"Plain","normalTexture":{"index":0},)"
        R"("pbrMetallicRoughness":{"baseColorTexture":{"index":0}}}]})";

    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto cache = context->GetSubsystem<ResourceCache>();
    const auto importer = ImportGLTF(context, gltf, GetTestSettings());

    auto material = cache->GetExistingResource<Material>("Test/Materials/Plain_Lit.xml");
    REQUIRE(material);
    CHECK_FALSE(material->GetTexture(ShaderResources::Albedo));
}

TEST_CASE("glTF importer shares one image file between textures with equal samplers")
{
    static const ea::string uri = "data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR4nGNoaGj4DwAFhAKAjM1mJgAAAABJRU5ErkJggg==";
    ea::string gltf = MakeTriangleGLTF(R"({"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"})",
        R"({"attributes":{"POSITION":0},"material":0},{"attributes":{"POSITION":0},"material":1},)"
        R"({"attributes":{"POSITION":0},"material":2},{"attributes":{"POSITION":0},"material":3})");
    gltf.pop_back();
    // The bytes are PNG data. The type of the source image selects the extension of the saved file.
    const ea::string jpegUri = "data:image/jpeg" + uri.substr(uri.find(';'));
    gltf += R"(,"images":[{"name":"Image","uri":")" + uri + R"("},{"name":"rough","uri":")" + jpegUri
        + R"("}],"samplers":[{"wrapS":33071}],)"
        R"("textures":[{"source":0},{"source":0},{"source":0,"sampler":0},{"source":1}],"materials":[)"
        R"({"name":"D","pbrMetallicRoughness":{"metallicRoughnessTexture":{"index":3}}},)"
        R"({"name":"A","pbrMetallicRoughness":{"baseColorTexture":{"index":0}}},)"
        R"({"name":"B","pbrMetallicRoughness":{"baseColorTexture":{"index":1}}},)"
        R"({"name":"C","pbrMetallicRoughness":{"baseColorTexture":{"index":2}}}]})";

    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto cache = context->GetSubsystem<ResourceCache>();
    const auto importer = ImportGLTF(context, gltf, GetTestSettings());

    const auto getTexture = [&](const ea::string& materialName)
    {
        auto material = cache->GetExistingResource<Material>("Test/Materials/" + materialName + "_Lit.xml");
        REQUIRE(material);
        REQUIRE(material->GetTexture(ShaderResources::Albedo));
        return material->GetTexture(ShaderResources::Albedo)->GetName();
    };
    auto repacked = cache->GetExistingResource<Material>("Test/Materials/D_Lit.xml");
    REQUIRE(repacked);
    REQUIRE(repacked->GetTexture(ShaderResources::Properties));
    CHECK(repacked->GetTexture(ShaderResources::Properties)->GetName() == "Test/Textures/rough.png");
    CHECK(getTexture("A") == "Test/Textures/Image.png");
    CHECK(getTexture("B") == "Test/Textures/Image.png");
    CHECK(getTexture("C") == "Test/Textures/Image_1.png");
}

TEST_CASE("glTF importer hides an extra LOD geometry before its distance")
{
    ea::string gltf = MakeTriangleGLTF(R"({"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"})",
        R"({"attributes":{"POSITION":0}})");
    gltf.replace(gltf.find(R"("meshes")"), ea::string::npos,
        R"("meshes":[{"name":"A_LOD0","primitives":[{"attributes":{"POSITION":0}}]},)"
        R"({"name":"A_LOD10","primitives":[{"attributes":{"POSITION":0}},{"attributes":{"POSITION":0}}]}],)"
        R"("nodes":[{"mesh":0},{"mesh":1}],"scenes":[{"nodes":[0,1]}],"scene":0})");

    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto cache = context->GetSubsystem<ResourceCache>();
    const auto importer = ImportGLTF(context, gltf, GetTestSettings());

    auto model = cache->GetExistingResource<Model>("Test/Models/A.mdl");
    REQUIRE(model);
    REQUIRE(model->GetNumGeometries() == 2);
    REQUIRE(model->GetNumGeometryLodLevels(1) == 2);
    CHECK(model->GetGeometry(1, 0)->GetLodDistance() == 0.0f);
    CHECK(model->GetGeometry(1, 0)->GetVertexCount() == 1);
    CHECK(model->GetGeometry(1, 1)->GetLodDistance() == 10.0f);
}
