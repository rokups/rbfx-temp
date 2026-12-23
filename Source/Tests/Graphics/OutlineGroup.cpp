// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Material.h>
#include <Urho3D/Graphics/OutlineGroup.h>
#include <Urho3D/Graphics/StaticModel.h>
#include <Urho3D/Scene/PrefabReader.h>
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

TEST_CASE("Outline group drawables follow node clone and prefab")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto root = scene->CreateChild("Root");
    auto group = root->CreateComponent<OutlineGroup>();
    auto drawable = root->CreateChild()->CreateComponent<StaticModel>();
    group->AddDrawable(drawable);

    const auto check = [](Node* node)
    {
        auto clonedGroup = node->GetComponent<OutlineGroup>();
        CHECK(clonedGroup->ContainsDrawable(node->GetChildren()[0]->GetComponent<StaticModel>()));
    };

    check(root->Clone());

    NodePrefab prefab;
    root->GeneratePrefab(prefab);
    prefab.NormalizeIds(context);
    check(scene->InstantiatePrefab(prefab));
}

TEST_CASE("Outline group prefab drops drawables outside of the prefab")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto external = scene->CreateChild()->CreateComponent<StaticModel>();
    auto root = scene->CreateChild("Root");
    auto group = root->CreateComponent<OutlineGroup>();
    group->AddDrawable(root->CreateChild()->CreateComponent<StaticModel>());
    group->AddDrawable(external);

    const auto internal = [](Node* node) { return node->GetChildren()[0]->GetComponent<StaticModel>(); };

    Node* clone = root->Clone();
    auto clonedGroup = clone->GetComponent<OutlineGroup>();
    CHECK(clonedGroup->GetDrawablesAttr().size() == 2);
    CHECK(clonedGroup->ContainsDrawable(internal(clone)));
    CHECK(clonedGroup->ContainsDrawable(external));

    NodePrefab prefab;
    root->GeneratePrefab(prefab);
    prefab.NormalizeIds(context);
    Node* instance = scene->InstantiatePrefab(prefab);
    auto instanceGroup = instance->GetComponent<OutlineGroup>();
    CHECK(instanceGroup->GetDrawablesAttr().size() == 1);
    CHECK(instanceGroup->ContainsDrawable(internal(instance)));
}

TEST_CASE("Outline group forgets destroyed drawables")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto group = scene->CreateComponent<OutlineGroup>();

    auto drawable = scene->CreateChild()->CreateComponent<StaticModel>();
    group->AddDrawable(drawable);
    CHECK(group->HasDrawables());

    drawable->GetNode()->Remove();
    CHECK_FALSE(group->HasDrawables());
}
