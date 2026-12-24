// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"
#include "../ModelUtils.h"

#include <Urho3D/Graphics/CustomGeometry.h>
#include <Urho3D/Graphics/Model.h>
#include <Urho3D/Physics/CollisionShape.h>
#include <Urho3D/Physics/PhysicsWorld.h>
#include <Urho3D/Physics/RigidBody.h>
#include <Urho3D/Resource/ResourceEvents.h>
#include <Urho3D/Graphics/Terrain.h>
#include <Urho3D/Resource/Image.h>
#include <Urho3D/Math/Ray.h>
#include <Urho3D/Scene/Scene.h>

#include <Bullet/BulletCollision/CollisionShapes/btCollisionShape.h>

TEST_CASE("Collision mesh without triangles gives no shape")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* node = scene->CreateChild("Mesh");
    node->CreateComponent<RigidBody>();
    auto custom = node->CreateComponent<CustomGeometry>();
    auto shape = node->CreateComponent<CollisionShape>();

    shape->SetCustomTriangleMesh(custom);
    CHECK_FALSE(shape->GetCollisionShape());

    shape->SetCustomGImpactMesh(custom);
    CHECK_FALSE(shape->GetCollisionShape());

    shape->SetTriangleMesh(MakeShared<Model>(context));
    CHECK_FALSE(shape->GetCollisionShape());
}

TEST_CASE("GImpact mesh shape follows the node scale")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* node = scene->CreateChild("Mesh");
    auto model = Tests::CreateSkinnedQuad_Model(context)->ExportModel();
    auto shape = node->CreateComponent<CollisionShape>();
    shape->SetGImpactMesh(model);

    const Vector3 size = shape->GetWorldBoundingBox().Size();
    node->SetScale(10.0f);
    CHECK(shape->GetWorldBoundingBox().Size().y_ > 9.0f * size.y_);
}

TEST_CASE("GImpact mesh shape follows a model reload")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto model = Tests::CreateSkinnedQuad_Model(context)->ExportModel();
    auto shape = scene->CreateChild("Mesh")->CreateComponent<CollisionShape>();
    shape->SetGImpactMesh(model);
    const SharedPtr<CollisionGeometryData> oldData{shape->GetGeometryData()};

    model->SendEvent(E_RELOADSTARTED);
    model->SendEvent(E_RELOADFINISHED);
    CHECK(shape->GetGeometryData() != oldData);
}

TEST_CASE("Shapes of one model share the data after a reload")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto model = Tests::CreateSkinnedQuad_Model(context)->ExportModel();
    auto first = scene->CreateChild("First")->CreateComponent<CollisionShape>();
    first->SetTriangleMesh(model);
    auto second = scene->CreateChild("Second")->CreateComponent<CollisionShape>();
    second->SetTriangleMesh(model);

    for (bool fullReload : {true, false})
    {
        const SharedPtr<CollisionGeometryData> oldData{first->GetGeometryData()};
        if (fullReload)
            model->SendEvent(E_RELOADSTARTED);
        model->SendEvent(E_RELOADFINISHED);

        CHECK(first->GetGeometryData() != oldData);
        CHECK(first->GetGeometryData() == second->GetGeometryData());
    }
}

TEST_CASE("Model set after a custom geometry replaces it")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* node = scene->CreateChild("Mesh");
    auto custom = node->CreateComponent<CustomGeometry>();
    auto shape = node->CreateComponent<CollisionShape>();
    shape->SetCustomTriangleMesh(custom);

    shape->SetModel(Tests::CreateSkinnedQuad_Model(context)->ExportModel());
    CHECK(shape->GetCollisionShape());
}

TEST_CASE("Terrain shape with a vertical scale sits at the scaled height")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* node = scene->CreateChild("Terrain");
    auto image = MakeShared<Image>(context);
    image->SetSize(33, 33, 1);
    image->Clear(Color(0.5f, 0.5f, 0.5f));
    auto terrain = node->CreateComponent<Terrain>();
    terrain->SetPatchSize(32);
    terrain->SetHeightMap(image);
    node->CreateComponent<RigidBody>();
    auto shape = node->CreateComponent<CollisionShape>();
    shape->SetTerrain();
    shape->SetSize({1.0f, 2.0f, 1.0f});

    PhysicsRaycastResult hit;
    scene->GetComponent<PhysicsWorld>()->RaycastSingle(hit, Ray{{0.0f, 1000.0f, 0.0f}, Vector3::DOWN}, 2000.0f);
    CHECK(hit.position_.y_ == Catch::Approx(2.0f * terrain->GetHeight(Vector3::ZERO)).margin(0.1));
}
