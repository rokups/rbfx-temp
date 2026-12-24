// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Camera.h>
#include <Urho3D/Scene/Scene.h>
#include <Urho3D/UI/View3D.h>

TEST_CASE("View3D keeps an owned scene when the view is set again")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto view = MakeShared<View3D>(context);
    WeakPtr<Scene> scene;
    Camera* camera{};
    {
        auto newScene = MakeShared<Scene>(context);
        scene = newScene;
        camera = newScene->CreateChild()->CreateComponent<Camera>();
        view->SetView(newScene, camera, true);
    }

    view->SetView(scene, camera, true);

    CHECK_FALSE(scene.Expired());
    CHECK(view->GetScene() == scene.Get());
}
