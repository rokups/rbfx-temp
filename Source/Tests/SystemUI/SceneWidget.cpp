// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Camera.h>
#include <Urho3D/Input/MoveAndOrbitComponent.h>
#include <Urho3D/SystemUI/SceneWidget.h>

TEST_CASE("SceneWidget LookAt sets the orbit rotation")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto widget = MakeShared<SceneWidget>(context);
    widget->CreateDefaultScene();
    const Vector3 center{10.0f, 20.0f, 30.0f};
    widget->LookAt(BoundingBox{center - Vector3::ONE, center + Vector3::ONE});

    // RenderContent takes the camera rotation from this component. A test cannot call it without SystemUI.
    Node* cameraNode = widget->GetCamera()->GetNode();
    const auto moveAndOrbit = cameraNode->GetComponent<MoveAndOrbitComponent>();
    REQUIRE(moveAndOrbit);
    const Vector3 direction = moveAndOrbit->GetYawPitchRotation() * Vector3::FORWARD;
    const Vector3 toCenter = center - cameraNode->GetPosition();
    CHECK(direction.DotProduct(toCenter.Normalized()) == Catch::Approx(1.0f).margin(0.001f));
}
