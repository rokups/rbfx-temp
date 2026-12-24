// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Core/CoreEvents.h>
#include <Urho3D/Input/FreeFlyController.h>
#include <Urho3D/Scene/Node.h>
#include <Urho3D/Scene/Scene.h>

using namespace Urho3D;

TEST_CASE("FreeFlyController keeps the update event while enabled")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto* controller = scene->CreateChild()->CreateComponent<FreeFlyController>();
    REQUIRE(controller->HasSubscribedToEvent(E_UPDATE));

    controller->OnSetEnabled();
    CHECK(controller->HasSubscribedToEvent(E_UPDATE));

    controller->SetEnabled(false);
    CHECK_FALSE(controller->HasSubscribedToEvent(E_UPDATE));
}
