// Copyright (c) 2017-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"
#include "../ModelUtils.h"

#include <Urho3D/Graphics/AnimatedModel.h>
#include <Urho3D/Graphics/Geometry.h>
#include <Urho3D/Graphics/IndexBuffer.h>
#include <Urho3D/Graphics/Model.h>
#include <Urho3D/Graphics/ModelView.h>
#include <Urho3D/Graphics/SoftwareModelAnimator.h>
#include <Urho3D/Graphics/Tangent.h>
#include <Urho3D/IO/FileSystem.h>
#include <Urho3D/Scene/Scene.h>

TEST_CASE("Simple model is constructed and desconstructed")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto modelView = MakeShared<ModelView>(context);

    VectorBuffer modelData;
    {
        // Set metadata
        modelView->AddMetadata("Metadata1", Vector3{ 1.5f, 0.5f, 1.0f });
        modelView->AddMetadata("Metadata2", "[tag]");

        // Set LODs
        auto& geometries = modelView->GetGeometries();
        geometries.resize(2);
        geometries[0].lods_.resize(1);
        geometries[1].lods_.resize(2);

        // Set geometry data
        Tests::AppendQuad(geometries[0].lods_[0], { 0.0f, 0.5f, 0.0f }, { 0.0f, Vector3::UP }, { 1.0f, 1.0f }, Color::WHITE);
        Tests::AppendQuad(geometries[0].lods_[0], { 0.0f, 0.5f, 0.0f }, { 90.0f, Vector3::UP }, { 1.0f, 1.0f }, Color::BLACK);
        Tests::AppendQuad(geometries[1].lods_[0], { 0.0f, 0.5f, 1.0f }, Quaternion::IDENTITY, { 2.0f, 2.0f }, Color::RED);
        Tests::AppendQuad(geometries[1].lods_[1], { 0.0f, 0.5f, 1.0f }, Quaternion::IDENTITY, { 2.0f, 2.0f }, Color::BLUE);

        geometries[1].lods_[0].lodDistance_ = 10.0f;
        geometries[1].lods_[1].lodDistance_ = 20.0f;

        // Set vertex format
        geometries[0].lods_[0].vertexFormat_ = Tests::GetVertexFormat();
        geometries[1].lods_[0].vertexFormat_ = Tests::GetVertexFormat();
        geometries[1].lods_[1].vertexFormat_ = Tests::GetVertexFormat();

        // Convert
        const auto model = modelView->ExportModel();
        REQUIRE(model);

        // Assert metadata here because metadata cannot be serialized to memory buffer
        CHECK(model->GetMetadata("Metadata1") == Variant(Vector3{ 1.5f, 0.5f, 1.0f }));
        CHECK(model->GetMetadata("Metadata2") == Variant("[tag]"));

        // Serialize
        model->RemoveAllMetadata();
        const bool modelSaved = model->Save(modelData);
        REQUIRE(modelSaved);

        modelData.Seek(0);
    }

    // Assert loaded
    auto model = MakeShared<Model>(context);
    const bool modelLoaded = model->Load(modelData);
    REQUIRE(modelLoaded);

    // Assert vertex data
    {
        const auto& vertexBuffers = model->GetVertexBuffers();
        REQUIRE(vertexBuffers.size() == 1);

        const auto vertexBuffer = vertexBuffers[0];
        REQUIRE(vertexBuffer->GetVertexCount() == 16);
        REQUIRE(vertexBuffer->GetVertexSize() == 28);

        const auto vertexElements = vertexBuffer->GetElements();
        REQUIRE(vertexElements.size() == 3);
        CHECK(vertexElements[0].semantic_ == SEM_POSITION);
        CHECK(vertexElements[0].type_ == TYPE_VECTOR3);
        CHECK(vertexElements[0].offset_ == 0);
        CHECK(vertexElements[1].semantic_ == SEM_NORMAL);
        CHECK(vertexElements[1].type_ == TYPE_VECTOR3);
        CHECK(vertexElements[1].offset_ == 12);
        CHECK(vertexElements[2].semantic_ == SEM_COLOR);
        CHECK(vertexElements[2].type_ == TYPE_UBYTE4_NORM);
        CHECK(vertexElements[2].offset_ == 24);

        const auto vertexData = vertexBuffer->GetUnpackedData();
        CHECK(vertexData[0] == Vector4{ -0.5f, 0.0f, 0.0f, 1.0f });
        CHECK(vertexData[1] == Vector4{ 0.0f, 0.0f, -1.0f, 0.0f });
        CHECK(vertexData[2] == Color::WHITE.ToVector4());
        CHECK(vertexData[4 * 3].Equals(Vector4{ 0.0f, 0.0f, 0.5f, 1.0f }));
        CHECK(vertexData[8 * 3] == Vector4{ -1.0f, -0.5f, 1.0f, 1.0f });
        CHECK(vertexData[12 * 3] == Vector4{ -1.0f, -0.5f, 1.0f, 1.0f });
    }

    // Assert index data
    {
        const auto& indexBuffers = model->GetIndexBuffers();
        REQUIRE(indexBuffers.size() == 1);

        const auto indexBuffer = indexBuffers[0];
        REQUIRE(indexBuffer->GetIndexCount() == 4 * 6);
        REQUIRE(indexBuffer->GetIndexSize() == 2);

        const auto indexData = indexBuffer->GetUnpackedData();
        CHECK(indexData[0] == 0);
        CHECK(indexData[1] == 2);
        CHECK(indexData[2] == 1);
        CHECK(indexData[6] == 4);
    }

    // Assert geometries
    {
        const auto& geometries = model->GetGeometries();
        REQUIRE(geometries.size() == 2);
        REQUIRE(geometries[0].size() == 1);
        REQUIRE(geometries[1].size() == 2);

        {
            const auto geometry1 = geometries[0][0];
            CHECK(geometry1->GetVertexStart() == 0);
            CHECK(geometry1->GetVertexCount() == 8);
            CHECK(geometry1->GetIndexStart() == 0);
            CHECK(geometry1->GetIndexCount() == 12);
            CHECK(geometry1->GetLodDistance() == 0.0f);
            CHECK(geometry1->GetPrimitiveType() == TRIANGLE_LIST);
            REQUIRE(geometry1->GetVertexBuffers().size() == 1);
            CHECK(geometry1->GetVertexBuffer(0) == model->GetVertexBuffers()[0]);
            CHECK(geometry1->GetIndexBuffer() == model->GetIndexBuffers()[0]);
        }

        {
            const auto geometry2 = geometries[1][0];
            CHECK(geometry2->GetVertexStart() == 8);
            CHECK(geometry2->GetVertexCount() == 4);
            CHECK(geometry2->GetIndexStart() == 12);
            CHECK(geometry2->GetIndexCount() == 6);
            CHECK(geometry2->GetLodDistance() == 10.0f);
            CHECK(geometry2->GetPrimitiveType() == TRIANGLE_LIST);
            REQUIRE(geometry2->GetVertexBuffers().size() == 1);
            CHECK(geometry2->GetVertexBuffer(0) == model->GetVertexBuffers()[0]);
            CHECK(geometry2->GetIndexBuffer() == model->GetIndexBuffers()[0]);
        }

        {
            const auto geometry3 = geometries[1][1];
            CHECK(geometry3->GetVertexStart() == 12);
            CHECK(geometry3->GetVertexCount() == 4);
            CHECK(geometry3->GetIndexStart() == 18);
            CHECK(geometry3->GetIndexCount() == 6);
            CHECK(geometry3->GetLodDistance() == 20.0f);
            CHECK(geometry3->GetPrimitiveType() == TRIANGLE_LIST);
            REQUIRE(geometry3->GetVertexBuffers().size() == 1);
            CHECK(geometry3->GetVertexBuffer(0) == model->GetVertexBuffers()[0]);
            CHECK(geometry3->GetIndexBuffer() == model->GetIndexBuffers()[0]);
        }
    }

    // Assert ModelView parsing
    {
        auto secondModelView = MakeShared<ModelView>(context);
        const bool modelImported = secondModelView->ImportModel(model);
        REQUIRE(modelImported);
        CHECK(modelView->GetGeometries() == secondModelView->GetGeometries());
        CHECK(modelView->GetBones() == secondModelView->GetBones());
    }
}

TEST_CASE("Model with multiple vertex formats is constructed and desconstructed")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto modelView = MakeShared<ModelView>(context);

    VectorBuffer modelData;
    {
        // Set LODs
        auto& geometries = modelView->GetGeometries();
        geometries.resize(2);
        geometries[0].lods_.resize(1);
        geometries[1].lods_.resize(3);

        // Set geometry data
        Tests::AppendQuad(geometries[0].lods_[0], { 0.0f, 0.5f, 0.0f }, { 0.0f, Vector3::UP }, { 1.0f, 1.0f }, Color::WHITE);
        Tests::AppendQuad(geometries[0].lods_[0], { 0.0f, 0.5f, 0.0f }, { 90.0f, Vector3::UP }, { 1.0f, 1.0f }, Color::BLACK);
        Tests::AppendQuad(geometries[1].lods_[0], { 0.0f, 0.5f, 1.0f }, Quaternion::IDENTITY, { 2.0f, 2.0f }, Color::RED);
        Tests::AppendQuad(geometries[1].lods_[1], { 0.0f, 0.5f, 1.0f }, Quaternion::IDENTITY, { 2.0f, 2.0f }, Color::BLUE);
        Tests::AppendQuad(geometries[1].lods_[2], { 0.0f, 0.5f, 1.0f }, Quaternion::IDENTITY, { 2.0f, 2.0f }, Color::BLUE);

        geometries[1].lods_[0].lodDistance_ = 10.0f;
        geometries[1].lods_[1].lodDistance_ = 20.0f;
        geometries[1].lods_[2].lodDistance_ = 30.0f;

        // Set vertex format
        geometries[0].lods_[0].vertexFormat_ = Tests::GetVertexFormat();

        geometries[1].lods_[0].vertexFormat_.position_ = TYPE_VECTOR3;

        geometries[1].lods_[1].vertexFormat_.position_ = TYPE_VECTOR3;
        geometries[1].lods_[1].vertexFormat_.normal_ = TYPE_VECTOR3;

        geometries[1].lods_[2].vertexFormat_ = Tests::GetVertexFormat();

        // Convert
        const auto model = modelView->ExportModel();
        REQUIRE(model);

        // Serialize
        const bool modelSaved = model->Save(modelData);
        REQUIRE(modelSaved);

        modelData.Seek(0);
    }

    // Assert loaded
    auto model = MakeShared<Model>(context);
    const bool modelLoaded = model->Load(modelData);
    REQUIRE(modelLoaded);

    // Assert that there are three different vertex buffers
    {
        const auto& vertexBuffers = model->GetVertexBuffers();
        ea::vector<ea::pair<unsigned, VertexBuffer*>> sortedVertexBuffers;
        for (VertexBuffer* vertexBuffer : vertexBuffers)
            sortedVertexBuffers.emplace_back(vertexBuffer->GetElements().size(), vertexBuffer);
        ea::sort(sortedVertexBuffers.begin(), sortedVertexBuffers.end());

        REQUIRE(sortedVertexBuffers.size() == 3);
        REQUIRE(sortedVertexBuffers[0].second->GetElements().size() == 1);
        REQUIRE(sortedVertexBuffers[0].second->GetVertexCount() == 4);
        REQUIRE(sortedVertexBuffers[1].second->GetElements().size() == 2);
        REQUIRE(sortedVertexBuffers[1].second->GetVertexCount() == 4);
        REQUIRE(sortedVertexBuffers[2].second->GetElements().size() == 3);
        REQUIRE(sortedVertexBuffers[2].second->GetVertexCount() == 12);
    }

    // Assert ModelView parsing
    {
        modelView->Normalize();

        auto secondModelView = MakeShared<ModelView>(context);
        const bool modelImported = secondModelView->ImportModel(model);
        REQUIRE(modelImported);
        CHECK(modelView->GetGeometries() == secondModelView->GetGeometries());
        CHECK(modelView->GetBones() == secondModelView->GetBones());
    }
}

TEST_CASE("Skeletal model is constructed and desconstructed")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto modelView = Tests::CreateSkinnedQuad_Model(context);

    VectorBuffer modelData;
    {
        // Convert
        const auto model = modelView->ExportModel();
        REQUIRE(model);
        REQUIRE(model->GetSkeleton().GetRootBone()->name_ == "Root");

        // Serialize
        const bool modelSaved = model->Save(modelData);
        REQUIRE(modelSaved);

        modelData.Seek(0);
    }

    // Assert loaded
    auto model = MakeShared<Model>(context);
    const bool modelLoaded = model->Load(modelData);
    REQUIRE(modelLoaded);

    // Assert ModelView parsing
    {
        auto secondModelView = MakeShared<ModelView>(context);
        const bool modelImported = secondModelView->ImportModel(model);
        REQUIRE(modelImported);
        CHECK(modelView->GetGeometries() == secondModelView->GetGeometries());
        CHECK(modelView->GetBones() == secondModelView->GetBones());
    }
}

TEST_CASE("Geometry bone mappings survive model import and export")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto modelView = Tests::CreateSkinnedQuad_Model(context);

    // More bones than one UBYTE4 index and one draw call can address
    ea::vector<BoneView> bones = modelView->GetBones();
    bones.resize(300, bones.back());
    modelView->SetBones(bones);

    GeometryView& geometry = modelView->GetGeometries()[0];
    geometry.boneMapping_ = {299, 1};
    for (ModelVertex& vertex : geometry.lods_[0].vertices_)
    {
        // Unused slots return as the first bone of the mapping
        vertex.blendIndices_ = {299.0f, 1.0f, 299.0f, 299.0f};
        vertex.blendWeights_ = {0.2f, 0.8f, 0.0f, 0.0f};
    }

    const auto model = modelView->ExportModel();
    REQUIRE(model->GetGeometryBoneMappings()[0] == ea::vector<unsigned>{299, 1});

    VectorBuffer modelData;
    REQUIRE(model->Save(modelData));
    modelData.Seek(0);
    auto loadedModel = MakeShared<Model>(context);
    REQUIRE(loadedModel->Load(modelData));
    REQUIRE(loadedModel->GetGeometryBoneMappings() == model->GetGeometryBoneMappings());

    auto secondModelView = MakeShared<ModelView>(context);
    REQUIRE(secondModelView->ImportModel(loadedModel));
    CHECK(modelView->GetGeometries() == secondModelView->GetGeometries());
}

TEST_CASE("Model with morphs is constructed and desconstructed")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto modelView = MakeShared<ModelView>(context);

    VectorBuffer modelData;
    {
        // Set LODs
        auto& geometries = modelView->GetGeometries();
        geometries.resize(3);
        geometries[0].lods_.resize(1);
        geometries[1].lods_.resize(1);
        geometries[2].lods_.resize(1);

        // Set geometry data
        Tests::AppendQuad(geometries[0].lods_[0], { 0.0f, 0.5f, 0.0f }, { 0.0f, Vector3::UP }, { 1.0f, 1.0f }, Color::WHITE);
        Tests::AppendQuad(geometries[1].lods_[0], { 0.0f, 0.5f, 0.0f }, { 90.0f, Vector3::UP }, { 1.0f, 1.0f }, Color::BLACK);
        Tests::AppendQuad(geometries[2].lods_[0], { 0.0f, 1.5f, 0.0f }, { 180.0f, Vector3::UP }, { 1.0f, 1.0f }, Color::BLACK);

        // Set morph #0 which affects geometry #0
        geometries[0].lods_[0].morphs_[0].push_back(ModelVertexMorph{ 1, { 0.5f, 1.0f, 0.0f } });
        geometries[0].lods_[0].morphs_[0].push_back(ModelVertexMorph{ 2, { 0.5f, 1.0f, 0.0f } });

        // Set morph #1 which affects geometry #0 and #1
        modelView->SetMorph(1, { "Morph #1", 0.5f });
        geometries[0].lods_[0].morphs_[1].push_back(ModelVertexMorph{ 1, { 0.5f, 1.0f, 0.0f } });
        geometries[1].lods_[0].morphs_[1].push_back(ModelVertexMorph{ 2, { 0.5f, 1.0f, 0.0f } });

        // Set morph #2 which affects geometry #1
        modelView->SetMorph(2, { "Morph #2", 0.7f });
        geometries[1].lods_[0].morphs_[2].push_back(ModelVertexMorph{ 2, { 0.5f, 1.0f, 0.0f } });

        // Set vertex format
        geometries[0].lods_[0].vertexFormat_ = Tests::GetVertexFormat();
        geometries[1].lods_[0].vertexFormat_.position_ = TYPE_VECTOR3;
        geometries[2].lods_[0].vertexFormat_ = Tests::GetVertexFormat();

        // Convert
        const auto model = modelView->ExportModel();
        REQUIRE(model);

        // Serialize
        const bool modelSaved = model->Save(modelData);
        REQUIRE(modelSaved);

        modelData.Seek(0);
    }

    // Assert loaded
    auto model = MakeShared<Model>(context);
    const bool modelLoaded = model->Load(modelData);
    REQUIRE(modelLoaded);

    // Assert that there are three morphs
    {
        const auto& morphs = model->GetMorphs();
        REQUIRE(morphs.size() == 3);
        CHECK(morphs[0].name_ == "");
        CHECK(morphs[0].weight_ == 0.0f);
        CHECK(morphs[0].buffers_.size() == 1);
        CHECK(morphs[0].buffers_.begin()->second.vertexCount_ == 2);
        CHECK(morphs[1].name_ == "Morph #1");
        CHECK(morphs[1].weight_ == 0.5f);
        CHECK(morphs[1].buffers_.size() == 2);
        CHECK(morphs[1].buffers_.begin()->second.vertexCount_ == 1);
        CHECK(ea::next(morphs[1].buffers_.begin())->second.vertexCount_ == 1);
        CHECK(morphs[2].name_ == "Morph #2");
        CHECK(morphs[2].weight_ == 0.7f);
        CHECK(morphs[2].buffers_.size() == 1);
        CHECK(morphs[2].buffers_.begin()->second.vertexCount_ == 1);
    }

    // Assert ModelView parsing
    {
        modelView->Normalize();

        auto secondModelView = MakeShared<ModelView>(context);
        const bool modelImported = secondModelView->ImportModel(model);
        REQUIRE(modelImported);
        CHECK(modelView->GetGeometries() == secondModelView->GetGeometries());
        CHECK(modelView->GetBones() == secondModelView->GetBones());
    }

}

TEST_CASE("Animation is serialized")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto animation = MakeShared<Animation>(context);

    VectorBuffer animationData;
    {
        animation->SetAnimationName("Test Animation");
        animation->SetLength(2.0f);

        {
            AnimationTrack* track = animation->CreateTrack("Track 1");
            track->channelMask_ = CHANNEL_POSITION;

            track->AddKeyFrame(AnimationKeyFrame{ 0.0f, Vector3::ONE });
            track->AddKeyFrame(AnimationKeyFrame{ 1.0f, Vector3::ONE * 1.5f });
            track->AddKeyFrame(AnimationKeyFrame{ 2.0f, Vector3::ONE * 2.0f });
        }

        {
            AnimationTrack* track = animation->CreateTrack("Track 2");
            track->channelMask_ = CHANNEL_POSITION | CHANNEL_ROTATION | CHANNEL_SCALE;

            track->AddKeyFrame(AnimationKeyFrame{ 0.0f, Vector3::ONE,
                Quaternion{ 30.0f, Vector3::UP }, Vector3::ONE * 0.2f });
            track->AddKeyFrame(AnimationKeyFrame{ 1.0f, Vector3::ONE * 1.5f,
                Quaternion{ 60.0f, Vector3::UP }, Vector3::ONE * 0.5f });
            track->AddKeyFrame(AnimationKeyFrame{ 2.0f, Vector3::ONE * 2.0f,
                Quaternion{ 90.0f, Vector3::UP }, Vector3::ONE * 0.8f });
        }

        {
            VariantAnimationTrack* track = animation->CreateVariantTrack("Track 3");

            track->AddKeyFrame(VariantAnimationKeyFrame{ 0.0f, Variant("A") });
            track->AddKeyFrame(VariantAnimationKeyFrame{ 1.0f, Variant("B") });
            track->AddKeyFrame(VariantAnimationKeyFrame{ 2.0f, Variant("C") });
        }

        const bool animationSaved = animation->Save(animationData);
        REQUIRE(animationSaved);

        animationData.Seek(0);
    }

    {
        auto secondAnimation = MakeShared<Animation>(context);
        const bool animationLoaded = secondAnimation->Load(animationData);
        REQUIRE(animationLoaded);

        CHECK(secondAnimation->GetAnimationName() == animation->GetAnimationName());
        CHECK(secondAnimation->GetLength() == animation->GetLength());
        CHECK(secondAnimation->GetNumTracks() == animation->GetNumTracks());
        CHECK(secondAnimation->GetNumVariantTracks() == animation->GetNumVariantTracks());

        {
            auto track = secondAnimation->GetTrack(ea::string{ "Track 1" });
            REQUIRE(track);
            REQUIRE(track->keyFrames_.size() == 3);
            CHECK(track->channelMask_ == CHANNEL_POSITION);
            CHECK(track->keyFrames_[2].time_ == 2.0f);
            CHECK(track->keyFrames_[2].position_.Equals(Vector3::ONE * 2.0f));
        }

        {
            auto track = secondAnimation->GetTrack(ea::string{ "Track 2" });
            REQUIRE(track);
            REQUIRE(track->keyFrames_.size() == 3);
            CHECK(track->channelMask_ == (CHANNEL_POSITION | CHANNEL_ROTATION | CHANNEL_SCALE));
            CHECK(track->keyFrames_[1].time_ == 1.0f);
            CHECK(track->keyFrames_[1].position_.Equals(Vector3::ONE * 1.5f));
            CHECK(track->keyFrames_[1].rotation_.Equals(Quaternion{ 60.0f, Vector3::UP }));
            CHECK(track->keyFrames_[1].scale_.Equals(Vector3::ONE * 0.5f));
        }

        {
            auto track = secondAnimation->GetVariantTrack(ea::string{ "Track 3" });
            REQUIRE(track);
            REQUIRE(track->keyFrames_.size() == 3);
            CHECK(track->keyFrames_[1].time_ == 1.0f);
            CHECK(track->keyFrames_[1].value_ == Variant("B"));
        }
    }
}

TEST_CASE("Mirrored geometry keeps a consistent tangent space")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto modelView = MakeShared<ModelView>(context);

    auto& geometries = modelView->GetGeometries();
    geometries.resize(1);
    geometries[0].lods_.resize(1);

    ModelVertex vertex;
    vertex.normal_ = {0.0f, 0.0f, 1.0f, 0.0f};
    vertex.tangent_ = {1.0f, 0.0f, 0.0f, 1.0f};
    vertex.binormal_ = {1.0f, 1.0f, 0.0f, 0.0f};
    geometries[0].lods_[0].vertices_ = {vertex};

    modelView->MirrorGeometriesX();

    const ModelVertex& mirrored = geometries[0].lods_[0].vertices_[0];
    CHECK(mirrored.tangent_ == Vector4{-1.0f, 0.0f, 0.0f, -1.0f});
    CHECK(mirrored.binormal_ == Vector4{-1.0f, 1.0f, 0.0f, 0.0f});
}

TEST_CASE("Removed animation triggers stay removed after save")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto fs = context->GetSubsystem<FileSystem>();
    const ea::string fileName = fs->GetTemporaryDir() + "rbfx-test-triggers.ani";
    const ea::string sidecarName = ReplaceExtension(fileName, ".xml");

    const auto load = [&]
    {
        auto result = MakeShared<Animation>(context);
        result->SetName(fileName);
        CHECK(result->LoadFile(fileName));
        return result;
    };

    auto animation = MakeShared<Animation>(context);
    animation->SetLength(1.0f);
    animation->AddTrigger(0.5f, false, 42);
    REQUIRE(animation->SaveFile(fileName));

    auto loaded = load();
    REQUIRE(loaded->GetTriggers().size() == 1);
    loaded->RemoveAllTriggers();
    REQUIRE(loaded->SaveFile(fileName));

    CHECK(load()->GetTriggers().empty());

    // ResetToDefault before the save
    REQUIRE(animation->SaveFile(fileName));
    loaded = load();
    loaded->ResetToDefault();
    REQUIRE(loaded->SaveFile(fileName));
    CHECK(load()->GetTriggers().empty());

    // Save to a second path first
    const ea::string otherName = fs->GetTemporaryDir() + "rbfx-test-triggers-other.ani";
    REQUIRE(animation->SaveFile(fileName));
    loaded = load();
    loaded->RemoveAllTriggers();
    REQUIRE(loaded->SaveFile(otherName));
    REQUIRE(loaded->SaveFile(fileName));
    CHECK(load()->GetTriggers().empty());

    fs->Delete(otherName);
    fs->Delete(ReplaceExtension(otherName, ".xml"));
    fs->Delete(fileName);
    fs->Delete(sidecarName);
}

TEST_CASE("Morph deltas of two vertex buffers are merged per vertex")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto makeVertexBuffer = [&](VertexElementSemantic semantic)
    {
        auto vertexBuffer = MakeShared<VertexBuffer>(context);
        vertexBuffer->SetShadowed(true);
        vertexBuffer->SetSize(3, {VertexElement{TYPE_VECTOR3, semantic}});
        const Vector3 data[3]{};
        vertexBuffer->Update(data);
        return vertexBuffer;
    };
    const ea::vector<SharedPtr<VertexBuffer>> vertexBuffers{
        makeVertexBuffer(SEM_POSITION), makeVertexBuffer(SEM_NORMAL)};

    auto indexBuffer = MakeShared<IndexBuffer>(context);
    indexBuffer->SetShadowed(true);
    indexBuffer->SetSize(3, false);
    const unsigned short indices[3]{0, 1, 2};
    indexBuffer->Update(indices);

    auto geometry = MakeShared<Geometry>(context);
    geometry->SetNumVertexBuffers(2);
    geometry->SetVertexBuffer(0, vertexBuffers[0]);
    geometry->SetVertexBuffer(1, vertexBuffers[1]);
    geometry->SetIndexBuffer(indexBuffer);
    geometry->SetDrawRange(TRIANGLE_LIST, 0, 3, 0, 3);

    const auto makeMorphBuffer = [](VertexMaskFlags elementMask)
    {
        VectorBuffer data;
        for (unsigned i = 0; i < 3; ++i)
        {
            data.WriteUInt(i);
            data.WriteVector3(Vector3::ONE);
        }

        VertexBufferMorph result;
        result.elementMask_ = elementMask;
        result.vertexCount_ = 3;
        result.dataSize_ = data.GetSize();
        result.morphData_ = ea::shared_array<unsigned char>(new unsigned char[data.GetSize()]);
        ea::copy_n(data.GetData(), data.GetSize(), result.morphData_.get());
        return result;
    };
    ModelMorph morph;
    morph.name_ = "Morph";
    morph.buffers_[0] = makeMorphBuffer(MASK_POSITION);
    morph.buffers_[1] = makeMorphBuffer(MASK_NORMAL);

    auto model = MakeShared<Model>(context);
    model->SetVertexBuffers(vertexBuffers, {}, {});
    model->SetIndexBuffers({indexBuffer});
    model->SetNumGeometries(1);
    model->SetGeometry(0, 0, geometry);
    model->SetMorphs({morph});

    auto modelView = MakeShared<ModelView>(context);
    REQUIRE(modelView->ImportModel(model));

    const auto& morphs = modelView->GetGeometries()[0].lods_[0].morphs_;
    REQUIRE(morphs.size() == 1);
    const ModelVertexMorphVector& deltas = morphs.begin()->second;
    REQUIRE(deltas.size() == 3);
    for (const ModelVertexMorph& delta : deltas)
    {
        CHECK(delta.positionDelta_ == Vector3::ONE);
        CHECK(delta.normalDelta_ == Vector3::ONE);
    }
}

TEST_CASE("Export skips a geometry LOD without vertex elements")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto modelView = MakeShared<ModelView>(context);
    auto& geometries = modelView->GetGeometries();
    geometries.resize(1);
    geometries[0].lods_.resize(1);
    Tests::AppendQuad(geometries[0].lods_[0], Vector3::ZERO, Quaternion::IDENTITY, Vector2::ONE, Color::WHITE);

    const auto model = modelView->ExportModel();
    REQUIRE(model);
    CHECK(model->GetVertexBuffers().empty());

    auto secondModelView = MakeShared<ModelView>(context);
    CHECK(secondModelView->ImportModel(model));
}

TEST_CASE("Geometry without LODs is not exported and a null geometry is imported")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto modelView = MakeShared<ModelView>(context);
    auto& geometries = modelView->GetGeometries();
    geometries.resize(2);
    geometries[1].lods_.resize(1);
    geometries[1].material_ = "Material.xml";
    geometries[1].lods_[0].vertexFormat_.position_ = TYPE_VECTOR3;
    Tests::AppendQuad(geometries[1].lods_[0], Vector3::ZERO, Quaternion::IDENTITY, Vector2::ONE, Color::WHITE);

    const auto model = modelView->ExportModel();
    CHECK(model->GetNumGeometries() == 1);
    CHECK(modelView->ExportMaterialList().names_ == StringVector{"Material.xml"});

    VectorBuffer modelData;
    CHECK(model->Save(modelData));

    model->SetNumGeometries(2);
    auto secondModelView = MakeShared<ModelView>(context);
    CHECK(secondModelView->ImportModel(model));
}

TEST_CASE("Non-indexed geometry with a vertex start is imported with local indices")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto modelView = MakeShared<ModelView>(context);
    auto& geometries = modelView->GetGeometries();
    geometries.resize(1);
    geometries[0].lods_.resize(1);
    geometries[0].lods_[0].vertexFormat_.position_ = TYPE_VECTOR3;
    Tests::AppendQuad(geometries[0].lods_[0], Vector3::ZERO, Quaternion::IDENTITY, Vector2::ONE, Color::WHITE);

    const auto model = modelView->ExportModel();
    Geometry* geometry = model->GetGeometry(0, 0);
    geometry->SetIndexBuffer(nullptr);
    REQUIRE(geometry->SetDrawRange(TRIANGLE_LIST, 0, 0, 1, 3));

    auto secondModelView = MakeShared<ModelView>(context);
    REQUIRE(secondModelView->ImportModel(model));
    CHECK(secondModelView->GetGeometries()[0].lods_[0].indices_ == ea::vector<unsigned>{0, 1, 2});
}

TEST_CASE("Model with empty buffers is saved and loaded")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto model = Tests::CreateSkinnedQuad_Model(context)->ExportModel();

    auto vertexBuffers = model->GetVertexBuffers();
    auto emptyVertexBuffer = MakeShared<VertexBuffer>(context);
    emptyVertexBuffer->SetShadowed(true);
    emptyVertexBuffer->SetSize(0, vertexBuffers[0]->GetElements());
    vertexBuffers.push_back(emptyVertexBuffer);
    REQUIRE(model->SetVertexBuffers(vertexBuffers, {}, {}));

    auto indexBuffers = model->GetIndexBuffers();
    auto emptyIndexBuffer = MakeShared<IndexBuffer>(context);
    emptyIndexBuffer->SetShadowed(true);
    emptyIndexBuffer->SetSize(0, false);
    indexBuffers.push_back(emptyIndexBuffer);
    REQUIRE(model->SetIndexBuffers(indexBuffers));

    VectorBuffer fileData;
    REQUIRE(model->Save(fileData));
    fileData.Seek(0);

    auto loadedModel = MakeShared<Model>(context);
    REQUIRE(loadedModel->Load(fileData));
    CHECK(loadedModel->GetVertexBuffers().size() == vertexBuffers.size());
    CHECK(loadedModel->GetIndexBuffers().size() == indexBuffers.size());
}

TEST_CASE("Damaged model file is rejected")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto modelView = Tests::CreateSkinnedQuad_Model(context);
    modelView->GetGeometries()[0].lods_[0].morphs_[0] = {{0, Vector3::UP, Vector3::ZERO, Vector3::ZERO}};
    modelView->SetMorphs({{"Morph", 0.0f}});
    const auto model = modelView->ExportModel();

    VectorBuffer fileData;
    REQUIRE(model->Save(fileData));
    const ByteVector bytes = fileData.GetBuffer();

    const auto loads = [&](const ByteVector& data)
    {
        MemoryBuffer buffer(data);
        return MakeShared<Model>(context)->Load(buffer);
    };
    REQUIRE(loads(bytes));

    // Truncate at each position before the optional geometry centers
    const unsigned requiredSize = bytes.size() - sizeof(Vector3);
    for (unsigned size = 0; size < requiredSize; ++size)
    {
        INFO(size);
        REQUIRE_FALSE(loads(ByteVector(bytes.begin(), bytes.begin() + size)));
    }

    // Vertex count of the first vertex buffer
    ByteVector hugeVertexCount = bytes;
    const unsigned huge = M_MAX_UNSIGNED;
    memcpy(&hugeVertexCount[12], &huge, sizeof(huge));
    CHECK_FALSE(loads(hugeVertexCount));

    // Index outside of the vertex buffer
    const unsigned short badIndex = 1000;
    model->GetIndexBuffers()[0]->UpdateRange(&badIndex, 0, 1);
    VectorBuffer badIndexData;
    REQUIRE(model->Save(badIndexData));
    CHECK_FALSE(loads(badIndexData.GetBuffer()));
}

TEST_CASE("Model save fails when the destination is full")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto modelView = Tests::CreateSkinnedQuad_Model(context);
    modelView->GetGeometries()[0].lods_[0].morphs_[0] = {{0, Vector3::UP, Vector3::ZERO, Vector3::ZERO}};
    modelView->SetMorphs({{"Morph", 0.0f}});
    const auto model = modelView->ExportModel();

    VectorBuffer fileData;
    REQUIRE(model->Save(fileData));

    ByteVector bytes(fileData.GetSize());
    for (unsigned size = 0; size < bytes.size(); ++size)
    {
        INFO(size);
        MemoryBuffer dest(bytes.data(), size);
        REQUIRE_FALSE(model->Save(dest));
    }
}

TEST_CASE("Model save fails for a geometry with an absent or unknown buffer")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto model = Tests::CreateSkinnedQuad_Model(context)->ExportModel();
    const auto other = Tests::CreateSkinnedQuad_Model(context)->ExportModel();
    Geometry* geometry = model->GetGeometry(0, 0);
    VectorBuffer fileData;
    REQUIRE(model->Save(fileData));

    geometry->SetVertexBuffer(0, other->GetVertexBuffers()[0]);
    CHECK_FALSE(model->Save(fileData));

    geometry->SetVertexBuffer(0, model->GetVertexBuffers()[0]);
    geometry->SetIndexBuffer(nullptr);
    CHECK_FALSE(model->Save(fileData));

    // A model with only empty geometries has no buffers and would not load
    auto emptyView = MakeShared<ModelView>(context);
    emptyView->GetGeometries().resize(1);
    emptyView->GetGeometries()[0].lods_.resize(1);
    CHECK_FALSE(emptyView->ExportModel()->Save(fileData));
}

TEST_CASE("Skeleton with an illegal bone count or parent is rejected")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    VectorBuffer hugeCount;
    hugeCount.WriteUInt(M_MAX_UNSIGNED);
    hugeCount.Seek(0);
    Skeleton skeleton;
    CHECK_FALSE(skeleton.Load(hugeCount));

    VectorBuffer badParent;
    badParent.WriteUInt(1);
    badParent.WriteString("Root");
    badParent.WriteUInt(1);
    badParent.Resize(badParent.GetSize() + 100);
    badParent.Seek(0);
    CHECK_FALSE(skeleton.Load(badParent));
}

TEST_CASE("Software skinning ignores a vertex buffer that it cannot clone")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto modelView = Tests::CreateSkinnedQuad_Model(context);
    modelView->GetGeometries()[0].lods_[0].vertexFormat_.position_ = TYPE_VECTOR4;
    modelView->GetGeometries()[0].lods_[0].vertexFormat_.normal_ = ModelVertexFormat::Undefined;

    auto animator = MakeShared<SoftwareModelAnimator>(context);
    animator->Initialize(modelView->ExportModel(), true, 4);
    CHECK(animator->GetVertexBuffers()[0] == nullptr);
}

TEST_CASE("Tangents of a triangle with degenerate UVs are orthogonal to the normal")
{
    GeometryLODView geometry;
    geometry.vertices_.resize(3);
    for (unsigned i = 0; i < 3; ++i)
    {
        geometry.vertices_[i].SetPosition({static_cast<float>(i % 2), static_cast<float>(i / 2), 0.0f});
        geometry.vertices_[i].SetNormal(Vector3::BACK);
        // Collinear texture coordinates
        geometry.vertices_[i].uv_[0] = {0.1f * i, 0.3f * i, 0.0f, 0.0f};
    }
    geometry.indices_ = {0, 1, 2};
    geometry.RecalculateTangents();

    for (const ModelVertex& vertex : geometry.vertices_)
    {
        CHECK(vertex.GetTangent().Length() == Catch::Approx(1.0f));
        CHECK(vertex.GetTangent().DotProduct(vertex.GetNormal()) == Catch::Approx(0.0f));
    }
}

TEST_CASE("Compatible model reload keeps the merged bone bounds")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto modelView = Tests::CreateSkinnedQuad_Model(context);
    const auto model = modelView->ExportModel();
    const auto reloadedModel = modelView->ExportModel();
    const BoundingBox bigBox{-10.0f, 10.0f};
    modelView->GetBones()[1].SetLocalBoundingBox(bigBox);
    const auto attachment = modelView->ExportModel();

    auto scene = MakeShared<Scene>(context);
    auto node = scene->CreateChild();
    auto master = node->CreateComponent<AnimatedModel>();
    master->SetModel(model);
    node->CreateComponent<AnimatedModel>()->SetModel(attachment);
    REQUIRE(master->GetSkeleton().GetBones()[1].boundingBox_ == bigBox);

    master->SetModel(reloadedModel);
    CHECK(master->GetSkeleton().GetBones()[1].boundingBox_ == bigBox);
}

TEST_CASE("Morph weight outside of the saved range is clamped only in the attribute")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto modelView = Tests::CreateSkinnedQuad_Model(context);
    modelView->GetGeometries()[0].lods_[0].morphs_[0] = {{0, Vector3::UP, Vector3::ZERO, Vector3::ZERO}};
    modelView->SetMorphs({{"Morph", 0.0f}});

    auto scene = MakeShared<Scene>(context);
    auto animatedModel = scene->CreateChild()->CreateComponent<AnimatedModel>();
    animatedModel->SetModel(modelView->ExportModel());

    animatedModel->SetMorphWeight(0u, 1.5f);
    CHECK(animatedModel->GetMorphWeight(0u) == 1.5f);
    CHECK(animatedModel->GetMorphsAttr() == ea::vector<unsigned char>{255});
    animatedModel->SetMorphWeight(0u, -0.5f);
    CHECK(animatedModel->GetMorphWeight(0u) == -0.5f);
    CHECK(animatedModel->GetMorphsAttr() == ea::vector<unsigned char>{0});
}

TEST_CASE("Animation XML keeps the tangents with their keyframes")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto xmlFile = MakeShared<XMLFile>(context);
    REQUIRE(xmlFile->FromString(R"(<animation name="Test" length="1">
        <variant name="Track" type="Float" interpolation="cubicspline">
            <keyframe time="1" type="Float" value="2"><intangent type="Float" value="20"/><outtangent type="Float" value="21"/></keyframe>
            <keyframe time="0" type="Float" value="1"><intangent type="Float" value="10"/><outtangent type="Float" value="11"/></keyframe>
        </variant>
    </animation>)"));

    auto animation = MakeShared<Animation>(context);
    REQUIRE(animation->LoadXML(xmlFile->GetRoot()));
    const VariantAnimationTrack* track = animation->GetVariantTrack(StringHash{"Track"});
    REQUIRE(track);
    CHECK(track->keyFrames_[0].value_.GetFloat() == 1.0f);
    CHECK(track->inTangents_[0].GetFloat() == 10.0f);
    CHECK(track->outTangents_[1].GetFloat() == 21.0f);
}

TEST_CASE("Morph vertex comparison includes the vertex index")
{
    CHECK_FALSE(ModelVertexMorph{1, Vector3::UP} == ModelVertexMorph{2, Vector3::UP});
    CHECK(ModelVertexMorph{1, Vector3::UP} == ModelVertexMorph{1, Vector3::UP});
}

TEST_CASE("Model clone keeps the metadata")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto model = MakeShared<Model>(context);
    model->AddMetadata("Key", 42);
    CHECK(model->Clone()->GetMetadata("Key").GetInt() == 42);
}

TEST_CASE("Software skinning of a vertex without weights gives no NaN")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto modelView = Tests::CreateSkinnedQuad_Model(context);
    modelView->GetGeometries()[0].lods_[0].vertexFormat_.blendWeights_ = TYPE_VECTOR4;
    for (ModelVertex& vertex : modelView->GetGeometries()[0].lods_[0].vertices_)
        vertex.blendWeights_ = Vector4::ZERO;

    auto animator = MakeShared<SoftwareModelAnimator>(context);
    animator->Initialize(modelView->ExportModel(), true, 2);
    animator->ResetAnimation();
    const ea::vector<Matrix3x4> transforms(3, Matrix3x4::IDENTITY);
    animator->ApplySkinning(transforms);

    // The GPU skinning also moves such a vertex to the origin
    const unsigned char* data = animator->GetVertexBuffers()[0]->GetShadowData();
    CHECK(*reinterpret_cast<const Vector3*>(data) == Vector3::ZERO);
}

TEST_CASE("Morph element that the vertex buffer does not have is skipped")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto modelView = Tests::CreateSkinnedQuad_Model(context);
    modelView->GetGeometries()[0].lods_[0].vertexFormat_.normal_ = ModelVertexFormat::Undefined;
    modelView->GetGeometries()[0].lods_[0].morphs_[0] = {{0, Vector3::UP}, {1, Vector3::UP}};
    modelView->SetMorphs({{"Morph", 0.0f}});

    // Make the morph data contain normals that the buffer does not have
    auto morphs = modelView->ExportModel()->GetMorphs();
    VertexBufferMorph& morph = morphs[0].buffers_.begin()->second;
    morph.elementMask_ = MASK_POSITION | MASK_NORMAL;
    VectorBuffer data;
    for (unsigned index : {0u, 1u})
    {
        data.WriteUInt(index);
        data.WriteVector3(Vector3::UP);
        data.WriteVector3(Vector3::ONE);
    }
    morph.dataSize_ = data.GetSize();
    morph.morphData_ = ea::shared_array<unsigned char>(new unsigned char[data.GetSize()]);
    ea::copy_n(data.GetData(), data.GetSize(), morph.morphData_.get());
    morphs[0].weight_ = 1.0f;

    auto animator = MakeShared<SoftwareModelAnimator>(context);
    animator->Initialize(modelView->ExportModel(), false, 4);
    animator->ResetAnimation();
    const VertexBuffer* buffer = animator->GetVertexBuffers()[0];
    const auto position = [&](unsigned index) {
        return *reinterpret_cast<const Vector3*>(buffer->GetShadowData() + index * buffer->GetVertexSize());
    };
    const Vector3 first = position(0);
    const Vector3 second = position(1);
    animator->ApplyMorphs(morphs);
    CHECK(position(0).Equals(first + Vector3::UP));
    CHECK(position(1).Equals(second + Vector3::UP));
}

TEST_CASE("Tangents are generated from the start index")
{
    struct Vertex { Vector3 position_; Vector3 normal_; Vector2 uv_; Vector4 tangent_; };
    Vertex vertices[] = {
        {{0, 0, 0}, {0, 0, 1}, {0, 0}},
        {{1, 0, 0}, {0, 0, 1}, {1, 0}},
        {{0, 1, 0}, {0, 0, 1}, {0, 1}},
        {{0, 0, 0}, {0, 0, 1}, {0, 0}},
        {{1, 0, 0}, {0, 0, 1}, {0, 1}},
        {{0, 1, 0}, {0, 0, 1}, {-1, 0}},
    };
    const unsigned short indices[] = {0, 1, 2, 3, 4, 5};

    GenerateTangents(vertices, sizeof(Vertex), indices, sizeof(unsigned short), 3, 3, offsetof(Vertex, normal_),
        offsetof(Vertex, uv_), offsetof(Vertex, tangent_));

    CHECK(vertices[3].tangent_.ToVector3().Equals(Vector3::DOWN));
}

TEST_CASE("Vertex packing clamps byte values")
{
    const Vector4 source{-1.0f, 2.0f, 0.5f, NAN};
    for (VertexElementType type : {TYPE_UBYTE4, TYPE_UBYTE4_NORM})
    {
        unsigned char packed[4]{};
        VertexBuffer::PackVertexData(&source, 1, packed, sizeof(packed), VertexElement{type, SEM_COLOR}, 0, 1);
        CHECK(int{packed[0]} == 0);
        CHECK(int{packed[1]} == (type == TYPE_UBYTE4 ? 2 : 255));
        CHECK(int{packed[2]} == (type == TYPE_UBYTE4 ? 1 : 128));
        CHECK(int{packed[3]} == 0);
    }
}

TEST_CASE("Inplace export stops when the model does not fit")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto modelView = Tests::CreateSkinnedQuad_Model(context);

    const auto model = MakeShared<Model>(context);
    modelView->ExportModel(model, ModelViewExportFlag::Inplace);
    CHECK(model->GetVertexBuffers().empty());
    CHECK(model->GetNumGeometries() == 0);
}
