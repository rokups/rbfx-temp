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
#include <Urho3D/Scene/SceneEvents.h>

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

TEST_CASE("2D distance length and motor angle survive joint creation")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    RigidBody2D* body = CreateBox(scene, Vector2::ZERO);
    RigidBody2D* other = CreateBox(scene, Vector2(4.0f, 0.0f));

    auto distance = body->GetNode()->CreateComponent<ConstraintDistance2D>();
    distance->SetOtherBodyAnchor(Vector2(4.0f, 0.0f));
    distance->SetOtherBody(other);
    REQUIRE(distance->GetJoint());
    CHECK(distance->GetLength() == Catch::Approx(4.0f));

    auto motor = body->GetNode()->CreateComponent<ConstraintMotor2D>();
    motor->SetAngularOffset(0.5f);
    motor->SetOtherBody(other);
    distance->SetLength(1.0f);
    distance->SetEnabled(false);
    distance->SetEnabled(true);

    CHECK(static_cast<b2DistanceJoint*>(distance->GetJoint())->GetLength() == 1.0f);
    CHECK(static_cast<b2MotorJoint*>(motor->GetJoint())->GetAngularOffset() == 0.5f);

    auto loaded = CloneScene(context, scene);
    Node* node = loaded->GetChildren()[0];
    CHECK(node->GetComponent<ConstraintDistance2D>()->GetLength() == 1.0f);
    CHECK(node->GetComponent<ConstraintMotor2D>()->GetAngularOffset() == 0.5f);
}

TEST_CASE("2D constraint uses a rigid body that is added later")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    RigidBody2D* other = CreateBox(scene, Vector2(3.0f, 0.0f));
    Node* node = scene->CreateChild();
    auto joint = node->CreateComponent<ConstraintRevolute2D>();
    joint->SetOtherBody(other);
    CHECK(!joint->GetJoint());

    node->CreateComponent<RigidBody2D>();
    CHECK(joint->GetJoint());
}

namespace
{

struct GearSetup
{
    ConstraintRevolute2D* jointA_{};
    ConstraintRevolute2D* jointB_{};
    ConstraintGear2D* gear_{};
};

GearSetup CreateGear(Scene* scene)
{
    RigidBody2D* ground = CreateBox(scene, Vector2::ZERO, BT_STATIC);
    RigidBody2D* wheelA = CreateBox(scene, Vector2(3.0f, 0.0f));
    RigidBody2D* wheelB = CreateBox(scene, Vector2(6.0f, 0.0f));

    GearSetup result;
    result.jointA_ = wheelA->GetNode()->CreateComponent<ConstraintRevolute2D>();
    result.jointA_->SetOtherBody(ground);
    result.jointB_ = wheelB->GetNode()->CreateComponent<ConstraintRevolute2D>();
    result.jointB_->SetOtherBody(ground);
    result.gear_ = wheelA->GetNode()->CreateComponent<ConstraintGear2D>();
    result.gear_->SetOtherBody(wheelB);
    result.gear_->SetOwnerConstraint(result.jointA_);
    result.gear_->SetOtherConstraint(result.jointB_);
    return result;
}

}

TEST_CASE("2D gear joint is released with its source joint")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    const GearSetup setup = CreateGear(scene);
    REQUIRE(setup.gear_->GetJoint());

    setup.jointB_->SetEnabled(false);
    CHECK(!setup.gear_->GetJoint());
    setup.jointB_->SetEnabled(true);
    CHECK(setup.gear_->GetJoint());

    setup.jointA_->Remove();
    CHECK(!setup.gear_->GetJoint());
}

TEST_CASE("2D joint attribute defaults are the initial values")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    for (StringHash type : {ConstraintPrismatic2D::GetTypeStatic(), ConstraintPulley2D::GetTypeStatic(),
             ConstraintGear2D::GetTypeStatic()})
    {
        const auto object = context->CreateObject(type);
        const auto serializable = static_cast<Serializable*>(object.Get());
        for (const AttributeInfo& info : *serializable->GetAttributes())
            CHECK(serializable->GetAttribute(info.name_) == serializable->GetAttributeDefault(info.name_));
    }
}

TEST_CASE("2D joint limits can be set in any order")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    RigidBody2D* body = CreateBox(scene, Vector2::ZERO);
    RigidBody2D* other = CreateBox(scene, Vector2(3.0f, 0.0f));
    auto revolute = body->GetNode()->CreateComponent<ConstraintRevolute2D>();
    revolute->SetOtherBody(other);
    auto prismatic = body->GetNode()->CreateComponent<ConstraintPrismatic2D>();
    prismatic->SetOtherBody(other);

    revolute->SetLowerAngle(1.0f);
    revolute->SetUpperAngle(2.0f);
    prismatic->SetLowerTranslation(1.0f);
    prismatic->SetUpperTranslation(2.0f);

    const auto joint = static_cast<b2RevoluteJoint*>(revolute->GetJoint());
    CHECK(joint->GetLowerLimit() == 1.0f);
    CHECK(joint->GetUpperLimit() == 2.0f);
    CHECK(static_cast<b2PrismaticJoint*>(prismatic->GetJoint())->GetUpperLimit() == 2.0f);
}

TEST_CASE("Unconfigured 2D pulley survives a world origin shift")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    scene->CreateChild()->CreateComponent<ConstraintPulley2D>();

    VariantMap eventData;
    eventData[WorldOriginPostUpdate::P_DELTA] = IntVector3(1, 0, 0);
    scene->SendEvent(E_WORLDORIGINPOSTUPDATE, eventData);
}

TEST_CASE("2D gear joint loads with its source joints")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    CreateGear(scene);

    auto loaded = CloneScene(context, scene);
    auto gear = loaded->GetChildren()[1]->GetComponent<ConstraintGear2D>();
    CHECK(gear->GetOwnerConstraint());
    CHECK(gear->GetOtherConstraint());
    CHECK(gear->GetJoint());
}

TEST_CASE("2D joint and shape come back when the node is enabled again")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    RigidBody2D* body = CreateBox(scene, Vector2::ZERO);
    RigidBody2D* other = CreateBox(scene, Vector2(3.0f, 0.0f));
    auto joint = body->GetNode()->CreateComponent<ConstraintRevolute2D>();
    joint->SetOtherBody(other);
    auto shape = body->GetNode()->GetComponent<CollisionBox2D>();

    body->GetNode()->SetEnabled(false);
    CHECK(!joint->GetJoint());
    CHECK(!shape->GetFixture());

    body->GetNode()->SetEnabled(true);
    CHECK(joint->GetJoint());
    CHECK(shape->GetFixture());
}

TEST_CASE("2D gear joint loads binary data without the source joints")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    RigidBody2D* wheelA = CreateBox(scene, Vector2::ZERO);
    RigidBody2D* wheelB = CreateBox(scene, Vector2(3.0f, 0.0f));
    auto gear = wheelA->GetNode()->CreateComponent<ConstraintGear2D>();

    VectorBuffer buffer;
    buffer.WriteBool(true); // Is Enabled
    buffer.WriteFloat(2.0f); // Ratio
    buffer.WriteBool(true); // Collide Connected
    buffer.WriteUInt(wheelB->GetNode()->GetID()); // Other Body NodeID
    buffer.Seek(0);
    gear->Load(buffer);
    gear->ApplyAttributes();

    CHECK(gear->GetRatio() == 2.0f);
    CHECK(gear->GetCollideConnected());
    CHECK(gear->GetOtherBody() == wheelB);
    CHECK_FALSE(gear->GetOwnerConstraint());
}
