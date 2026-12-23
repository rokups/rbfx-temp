// Copyright (c) 2017-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"
#include "../ModelUtils.h"

#include <Urho3D/Scene/Scene.h>
#include <Urho3D/Graphics/IndexBuffer.h>
#include <Urho3D/Graphics/Model.h>
#include <Urho3D/Graphics/Geometry.h>
#include <Urho3D/Graphics/StaticModel.h>
#include <Urho3D/Graphics/CustomGeometry.h>
#include <Urho3D/IO/File.h>
#include <Urho3D/IO/FileSystem.h>

TEST_CASE("Empty geometry skipped in batch")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto node = scene->CreateChild();
    auto staticModel = node->CreateComponent<StaticModel>();

    // Create model with empty geometry
    auto geometry = MakeShared<Geometry>(context);
    auto model = MakeShared<Model>(context);
    auto vb = MakeShared<VertexBuffer>(context);
    vb->SetShadowed(true);
    vb->SetSize(0, 0);
    model->SetVertexBuffers({vb}, {}, {});
    auto ib = MakeShared<IndexBuffer>(context);
    ib->SetShadowed(true);
    ib->SetSize(0, false);
    REQUIRE(model->SetIndexBuffers({ib}));
    REQUIRE(geometry->SetVertexBuffer(0, vb));
    geometry->SetIndexBuffer(ib);
    REQUIRE(geometry->SetDrawRange(PrimitiveType::LINE_LIST, 0, 0));
    model->SetNumGeometries(1);
    REQUIRE(model->SetNumGeometryLodLevels(0, 1));
    REQUIRE(model->SetGeometry(0, 0, geometry));

    // Check that geometry is set correctly to null
    staticModel->SetModel(model);
    auto& batches = staticModel->GetBatches();
    REQUIRE(batches.size() == 1);
    REQUIRE(batches[0].geometry_ == nullptr);
}


TEST_CASE("Non-empty geometry is present at batch")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto node = scene->CreateChild();
    auto staticModel = node->CreateComponent<StaticModel>();

    // Create model with geometry
    auto geometry = MakeShared<Geometry>(context);
    auto model = MakeShared<Model>(context);
    auto vb = MakeShared<VertexBuffer>(context);
    vb->SetShadowed(true);
    vb->SetSize(0, 0);
    model->SetVertexBuffers({vb}, {}, {});
    auto ib = MakeShared<IndexBuffer>(context);
    ib->SetShadowed(true);
    ib->SetSize(2, false);
    REQUIRE(model->SetIndexBuffers({ib}));
    REQUIRE(geometry->SetVertexBuffer(0, vb));
    geometry->SetIndexBuffer(ib);
    REQUIRE(geometry->SetDrawRange(PrimitiveType::LINE_LIST, 0, 2));
    model->SetNumGeometries(1);
    REQUIRE(model->SetNumGeometryLodLevels(0, 1));
    REQUIRE(model->SetGeometry(0, 0, geometry));

    // Check that geometry is set correctly to null
    staticModel->SetModel(model);
    auto& batches = staticModel->GetBatches();
    REQUIRE(batches.size() == 1);
    REQUIRE(batches[0].geometry_ == geometry);
}

TEST_CASE("OBJ export of a geometry without UV refers to no texture coordinates")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto staticModel = scene->CreateChild()->CreateComponent<StaticModel>();

    const Vector3 vertices[] = {Vector3::ZERO, Vector3::UP, Vector3::UP, Vector3::UP, Vector3::RIGHT, Vector3::UP};
    const unsigned short indices[] = {0, 1, 2};
    auto vb = MakeShared<VertexBuffer>(context);
    vb->SetShadowed(true);
    vb->SetSize(3, MASK_POSITION | MASK_NORMAL);
    vb->Update(vertices);
    auto ib = MakeShared<IndexBuffer>(context);
    ib->SetShadowed(true);
    ib->SetSize(3, false);
    ib->Update(indices);
    auto geometry = MakeShared<Geometry>(context);
    geometry->SetVertexBuffer(0, vb);
    geometry->SetIndexBuffer(ib);
    geometry->SetDrawRange(TRIANGLE_LIST, 0, 3);
    auto model = MakeShared<Model>(context);
    model->SetNumGeometries(1);
    model->SetGeometry(0, 0, geometry);
    staticModel->SetModel(model);

    const ea::string fileName = context->GetSubsystem<FileSystem>()->GetTemporaryDir() + "rbfx-test-export.obj";
    {
        File file(context, fileName, FILE_WRITE);
        REQUIRE(WriteDrawablesToOBJ({staticModel}, &file, false, false, false));
    }
    File file(context, fileName, FILE_READ);
    ea::string text;
    while (!file.IsEof())
        text += file.ReadLine() + "\n";
    file.Close();
    context->GetSubsystem<FileSystem>()->Delete(fileName);

    CHECK(text.contains("f 1//1 2//2 3//3"));
}

TEST_CASE("StaticModel scale in lightmap updates the batches")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto staticModel = scene->CreateChild()->CreateComponent<StaticModel>();
    auto model = MakeShared<Model>(context);
    model->SetNumGeometries(1);
    staticModel->SetModel(model);
    staticModel->SetBakeLightmap(true);
    const auto& batches = staticModel->GetBatches();
    REQUIRE(batches[0].geometryType_ == GEOM_STATIC_NOINSTANCING);

    staticModel->SetScaleInLightmap(0.0f);
    CHECK(batches[0].geometryType_ == GEOM_STATIC);
    staticModel->SetAttribute("Scale in Lightmap", 1.0f);
    CHECK(batches[0].geometryType_ == GEOM_STATIC_NOINSTANCING);
}
