// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Physics2D/RigidBody2D.h>
#include <Urho3D/Scene/Scene.h>

using namespace Urho3D;

TEST_CASE("2D body keeps its settings in a new scene and after a disable")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto scene2 = MakeShared<Scene>(context);
    SharedPtr<Node> node(scene->CreateChild());
    auto body = node->CreateComponent<RigidBody2D>();
    body->SetBodyType(BT_DYNAMIC);
    body->SetLinearDamping(0.5f);
    body->SetAngularDamping(0.25f);
    body->SetAllowSleep(false);
    body->SetFixedRotation(true);
    body->SetBullet(true);
    body->SetGravityScale(2.0f);
    body->SetLinearVelocity(Vector2(1.0f, 2.0f));

    scene2->AddChild(node);
    body->SetEnabled(false);
    body->SetEnabled(true);

    CHECK(body->GetBodyType() == BT_DYNAMIC);
    CHECK(body->GetLinearDamping() == 0.5f);
    CHECK(body->GetAngularDamping() == 0.25f);
    CHECK(!body->IsAllowSleep());
    CHECK(body->IsFixedRotation());
    CHECK(body->IsBullet());
    CHECK(body->GetGravityScale() == 2.0f);
    CHECK(body->GetLinearVelocity() == Vector2(1.0f, 2.0f));

    node->SetEnabled(false);
    scene->AddChild(node);
    CHECK(!body->GetBody()->IsActive());
}

TEST_CASE("Moved sleeping 2D body wakes up")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* node = scene->CreateChild();
    auto body = node->CreateComponent<RigidBody2D>();
    body->SetBodyType(BT_DYNAMIC);
    body->SetAwake(false);

    node->SetPosition2D(Vector2(0.0f, 5.0f));
    CHECK(body->IsAwake());
}
