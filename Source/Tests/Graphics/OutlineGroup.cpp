// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Material.h>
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

TEST_CASE("Outline material follows its reference material")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto group = scene->CreateComponent<OutlineGroup>();

    auto reference = MakeShared<Material>(context);
    Material* outline = group->GetOutlineMaterial(reference);
    CHECK(outline->GetCullMode() == CULL_CCW);

    reference->SetShaderParameter("UOffset", Vector4(1.0f, 0.0f, 0.0f, 0.5f));
    reference->SetCullMode(CULL_NONE);
    CHECK(group->GetOutlineMaterial(reference) == outline);
    CHECK(outline->GetShaderParameter("UOffset") == Variant(Vector4(1.0f, 0.0f, 0.0f, 0.5f)));
    CHECK(outline->GetCullMode() == CULL_NONE);

    auto other = MakeShared<Material>(context);
    CHECK(group->GetOutlineMaterial(other) != outline);
}
