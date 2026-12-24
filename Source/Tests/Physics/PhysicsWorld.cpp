// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Physics/CollisionShape.h>
#include <Urho3D/Physics/PhysicsEvents.h>
#include <Urho3D/Physics/PhysicsEvents.h>
#include <Urho3D/Physics/PhysicsWorld.h>
#include <Urho3D/Physics/RigidBody.h>
#include <Urho3D/Scene/Scene.h>

namespace
{

constexpr float TimeStep = 1.0f / 60.0f;

/// Scene with a static floor whose top is at Y=0.
SharedPtr<Scene> CreatePhysicsScene(Context* context)
{
    auto scene = MakeShared<Scene>(context);
    scene->CreateComponent<PhysicsWorld>();

    Node* floorNode = scene->CreateChild("Floor");
    floorNode->CreateComponent<RigidBody>();
    floorNode->CreateComponent<CollisionShape>()->SetStaticPlane();
    return scene;
}

RigidBody* CreateBox(Scene* scene, const Vector3& position, float mass = 1.0f)
{
    Node* node = scene->CreateChild("Box");
    node->SetPosition(position);
    auto body = node->CreateComponent<RigidBody>();
    body->SetMass(mass);
    node->CreateComponent<CollisionShape>()->SetBox(Vector3::ONE);
    return body;
}

void Step(Scene* scene, unsigned count = 1)
{
    for (unsigned i = 0; i < count; ++i)
        scene->GetComponent<PhysicsWorld>()->Update(TimeStep);
}

/// Counts of the collision events of the world.
struct EventCounter : public Object
{
    URHO3D_OBJECT(EventCounter, Object);

    EventCounter(Scene* scene)
        : Object(scene->GetContext())
    {
        auto world = scene->GetComponent<PhysicsWorld>();
        SubscribeToEvent(world, E_PHYSICSCOLLISIONSTART, [this](VariantMap& eventData)
        {
            ++start_;
            maxStartContacts_ = ea::max(maxStartContacts_, NumContacts(eventData));
        });
        SubscribeToEvent(world, E_PHYSICSCOLLISION, [this](VariantMap& eventData)
        {
            ++ongoing_;
            maxContacts_ = ea::max(maxContacts_, NumContacts(eventData));
        });
        SubscribeToEvent(world, E_PHYSICSCOLLISIONEND, [this](VariantMap&) { ++end_; });
    }

    static unsigned NumContacts(VariantMap& eventData)
    {
        // Position, normal, distance and impulse
        return eventData[PhysicsCollision::P_CONTACTS].GetBuffer().size() / (8 * sizeof(float));
    }

    ea::string ToString() const
    {
        return Format("start={} ongoing={} end={} contacts={}", start_, ongoing_, end_, maxContacts_);
    }

    unsigned start_{};
    unsigned ongoing_{};
    unsigned end_{};
    unsigned maxStartContacts_{};
    unsigned maxContacts_{};
};

} // namespace

TEST_CASE("Raycast for all hits replaces the result and gives the fraction of each hit")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    // No floor, Bullet reports two hits for a vertical ray on a plane
    auto scene = MakeShared<Scene>(context);
    CreateBox(scene, {0.0f, 2.0f, 0.0f}, 0.0f);
    CreateBox(scene, {0.0f, 6.0f, 0.0f}, 0.0f);
    auto world = scene->GetComponent<PhysicsWorld>();

    ea::vector<PhysicsRaycastResult> result(5);
    world->Raycast(result, Ray{{0.0f, 10.0f, 0.0f}, Vector3::DOWN}, 20.0f);

    REQUIRE(result.size() == 2);
    for (const PhysicsRaycastResult& hit : result)
        CHECK(hit.hitFraction_ == Catch::Approx(hit.distance_ / 20.0f).margin(0.01));
}

TEST_CASE("Collision layers above 16 bits work")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto world = scene->CreateComponent<PhysicsWorld>();
    RigidBody* body = CreateBox(scene, Vector3::ZERO, 0.0f);
    body->SetCollisionLayer(1u << 16);
    const Ray ray{{0.0f, 10.0f, 0.0f}, Vector3::DOWN};

    PhysicsRaycastResult hit;
    world->RaycastSingle(hit, ray, 20.0f, 1u << 16);
    CHECK(hit.body_ == body);
    world->RaycastSingle(hit, ray, 20.0f, 0x8000);
    CHECK(hit.body_ == nullptr);
}

TEST_CASE("Segmented raycast tests the whole ray")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto world = scene->CreateComponent<PhysicsWorld>();
    // The top face is 9.8 units from the origin of the ray
    RigidBody* body = CreateBox(scene, {0.0f, -0.3f, 0.0f}, 0.0f);

    PhysicsRaycastResult hit;
    world->RaycastSingleSegmented(hit, Ray{{0.0f, 10.0f, 0.0f}, Vector3::DOWN}, 10.0f, 1.0f, M_MAX_UNSIGNED, 0.1f);
    CHECK(hit.body_ == body);
    CHECK(hit.hitFraction_ == Catch::Approx(0.98f).margin(0.01));
}

TEST_CASE("Overlap queries find a body whose mask lacks bit 0")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto world = scene->CreateComponent<PhysicsWorld>();
    RigidBody* body = CreateBox(scene, Vector3::ZERO, 0.0f);
    body->SetCollisionMask(2);

    ea::vector<RigidBody*> result;
    world->GetRigidBodies(result, Sphere{Vector3::ZERO, 1.0f});
    CHECK(result == ea::vector<RigidBody*>{body});
    world->GetRigidBodies(result, BoundingBox{-Vector3::ONE, Vector3::ONE});
    CHECK(result == ea::vector<RigidBody*>{body});
}

TEST_CASE("Collision events of a compound shape")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = CreatePhysicsScene(context);

    Node* node = scene->CreateChild("Compound");
    node->SetPosition({0.0f, 0.55f, 0.0f});
    node->CreateComponent<RigidBody>()->SetMass(1.0f);
    node->CreateComponent<CollisionShape>()->SetBox(Vector3::ONE, {-2.0f, 0.0f, 0.0f});
    node->CreateComponent<CollisionShape>()->SetBox(Vector3::ONE, {2.0f, 0.0f, 0.0f});
    EventCounter events(scene);

    Step(scene, 60);
    CHECK(events.start_ == 1);
    // Both boxes touch the floor with 3 points each. One manifold alone has 3.
    CHECK(events.maxContacts_ == 6);
}

TEST_CASE("Collision handler can remove or disable a body")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = CreatePhysicsScene(context);
    auto first = CreateBox(scene, {0.0f, 0.55f, 0.0f});
    auto second = CreateBox(scene, {5.0f, 0.55f, 0.0f});
    EventCounter events(scene);

    events.SubscribeToEvent(first->GetNode(), E_NODECOLLISIONSTART, [&](VariantMap&) { first->GetNode()->Remove(); });
    events.SubscribeToEvent(second->GetNode(), E_NODECOLLISIONSTART, [&](VariantMap&) { second->SetEnabled(false); });

    Step(scene, 30);
    CHECK(events.start_ == 2);
    CHECK_FALSE(second->IsEnabled());
}

TEST_CASE("Collision events of a body that rests, sleeps, wakes and leaves")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = CreatePhysicsScene(context);
    auto body = CreateBox(scene, {0.0f, 0.6f, 0.0f});
    EventCounter events(scene);

    Step(scene, 300);
    REQUIRE_FALSE(body->IsActive());
    CHECK(events.start_ == 1);
    CHECK(events.end_ == 0);
    ea::vector<RigidBody*> touching;
    body->GetCollidingBodies(touching);
    CHECK(touching.size() == 1);

    body->Activate();
    Step(scene, 10);
    CHECK(events.start_ == 1);
    CHECK(events.end_ == 0);

    body->GetNode()->SetPosition({0.0f, 10.0f, 0.0f});
    Step(scene, 5);
    CHECK(events.end_ == 1);
}

TEST_CASE("Sleeping body that is disabled ends its collision")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = CreatePhysicsScene(context);
    auto body = CreateBox(scene, {0.0f, 0.55f, 0.0f});
    EventCounter events(scene);

    Step(scene, 300);
    REQUIRE_FALSE(body->IsActive());
    body->SetEnabled(false);
    Step(scene, 2);
    CHECK(events.end_ == 1);
}

TEST_CASE("Physics FPS attribute is clamped")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto world = scene->CreateComponent<PhysicsWorld>();

    world->SetAttribute("Physics FPS", 0);
    CHECK(world->GetFps() == 1);
}

TEST_CASE("Collision events of a body that falls through a trigger")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = CreatePhysicsScene(context);
    CreateBox(scene, {0.0f, 3.0f, 0.0f}, 0.0f)->SetTrigger(true);
    CreateBox(scene, {0.0f, 6.0f, 0.0f});
    EventCounter events(scene);

    Step(scene, 120);
    // The body enters and leaves the trigger, then rests on the floor. The same counts as before the changes.
    CHECK(events.start_ == 3);
    CHECK(events.end_ == 2);
}
