// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/IO/VectorBuffer.h>
#include <Urho3D/Physics2D/CollisionBox2D.h>
#include <Urho3D/Physics2D/CollisionChain2D.h>
#include <Urho3D/Physics2D/CollisionCircle2D.h>
#include <Urho3D/Physics2D/CollisionPolygon2D.h>
#include <Urho3D/Physics2D/ConstraintDistance2D.h>
#include <Urho3D/Physics2D/ConstraintGear2D.h>
#include <Urho3D/Physics2D/ConstraintMotor2D.h>
#include <Urho3D/Physics2D/ConstraintPrismatic2D.h>
#include <Urho3D/Physics2D/ConstraintPulley2D.h>
#include <Urho3D/Physics2D/ConstraintRevolute2D.h>
#include <Urho3D/Physics2D/PhysicsEvents2D.h>
#include <Urho3D/Physics2D/PhysicsWorld2D.h>
#include <Urho3D/Physics2D/RigidBody2D.h>
#include <Urho3D/Scene/Scene.h>

using namespace Urho3D;

namespace
{

/// Create a node with a rigid body and a box of size 1x1.
RigidBody2D* CreateBox(Node* parent, const Vector2& position, BodyType2D type = BT_DYNAMIC)
{
    Node* node = parent->CreateChild();
    node->SetPosition2D(position);
    auto body = node->CreateComponent<RigidBody2D>();
    body->SetBodyType(type);
    auto shape = node->CreateComponent<CollisionBox2D>();
    shape->SetSize(Vector2::ONE);
    shape->SetDensity(1.0f);
    return body;
}

/// Save the scene and load it into a new scene.
SharedPtr<Scene> CloneScene(Context* context, Scene* scene)
{
    // XML omits default values, so the defaults are part of the test
    VectorBuffer buffer;
    REQUIRE(scene->SaveXML(buffer));
    buffer.Seek(0);
    auto result = MakeShared<Scene>(context);
    REQUIRE(result->LoadXML(buffer));
    return result;
}

}

TEST_CASE("2D contact handler can create bodies and joints")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    CreateBox(scene, Vector2::ZERO, BT_STATIC);
    RigidBody2D* body = CreateBox(scene, Vector2(0.0f, 0.9f));
    RigidBody2D* anchor = CreateBox(scene, Vector2(5.0f, 0.0f), BT_STATIC);

    ConstraintRevolute2D* joint{};
    RigidBody2D* newBody{};
    CollisionCircle2D* newShape{};
    scene->SubscribeToEvent(body->GetNode(), E_NODEUPDATECONTACT2D, [&](VariantMap&)
    {
        if (joint)
            return;
        joint = body->GetNode()->CreateComponent<ConstraintRevolute2D>();
        joint->SetOtherBody(anchor);
        newShape = body->GetNode()->CreateComponent<CollisionCircle2D>();
        newBody = CreateBox(scene, Vector2(10.0f, 0.0f));
    });
    scene->Update(1.0f / 60.0f);

    REQUIRE(joint);
    CHECK(joint->GetJoint());
    CHECK(newShape->GetFixture());
    CHECK(newBody->GetBody());
}
