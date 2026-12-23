// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/OutlineGroup.h>
#include <Urho3D/Graphics/StaticModel.h>
#include <Urho3D/Scene/Scene.h>

TEST_CASE("Outline group finds each of its drawables")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto group = scene->CreateComponent<OutlineGroup>();

    ea::vector<StaticModel*> drawables;
    for (unsigned i = 0; i < 16; ++i)
    {
        drawables.push_back(scene->CreateChild()->CreateComponent<StaticModel>());
        group->AddDrawable(drawables.back());
    }

    for (StaticModel* drawable : drawables)
        CHECK(group->ContainsDrawable(drawable));
}
