// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Input/Input.h>
#include <Urho3D/Input/InputEvents.h>
#include <Urho3D/Input/MoveAndOrbitComponent.h>
#include <Urho3D/Input/MoveAndOrbitController.h>
#include <Urho3D/Scene/Node.h>
#include <Urho3D/Scene/Scene.h>

using namespace Urho3D;

namespace
{
// The first input event connects the component, but it needs Graphics. Call the private function instead.
struct Connect
{
    friend auto GetMember(Connect);
};
template <class Tag, auto Member> struct Access
{
    friend auto GetMember(Tag) { return Member; }
};
template struct Access<Connect, &MoveAndOrbitController::ConnectToComponent>;
} // namespace

TEST_CASE("MoveAndOrbitController stops the movement when disabled or removed")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto* node = scene->CreateChild();
    auto* component = node->CreateComponent<MoveAndOrbitComponent>();
    auto* controller = node->CreateComponent<MoveAndOrbitController>();

    (controller->*GetMember(Connect{}))();

    component->SetVelocity(Vector3::FORWARD);
    controller->SetEnabled(false);
    CHECK(component->GetVelocity() == Vector3::ZERO);

    controller->SetEnabled(true);
    component->SetVelocity(Vector3::FORWARD);
    node->RemoveComponent(controller);
    CHECK(component->GetVelocity() == Vector3::ZERO);
}

TEST_CASE("MoveAndOrbitController can be enabled while the scene is paused")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto* controller = scene->CreateChild()->CreateComponent<MoveAndOrbitController>();

    scene->SetUpdateEnabled(false);
    controller->SetEnabled(false);
    controller->SetEnabled(true);
    CHECK(controller->HasSubscribedToEvent(E_INPUTEND));

    // A paused scene ignores the input. The handler returns before it needs Graphics.
    VariantMap args;
    context->GetSubsystem<Input>()->SendEvent(E_INPUTEND, args);
}

TEST_CASE("MoveAndOrbitController follows the enabled state")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto* controller = scene->CreateChild()->CreateComponent<MoveAndOrbitController>();
    REQUIRE(controller->HasSubscribedToEvent(E_INPUTEND));

    controller->SetEnabled(false);
    CHECK_FALSE(controller->HasSubscribedToEvent(E_INPUTEND));

    controller->SetEnabled(true);
    CHECK(controller->HasSubscribedToEvent(E_INPUTEND));
}
