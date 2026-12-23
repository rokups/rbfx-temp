// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/StaticModelGroup.h>
#include <Urho3D/Scene/Scene.h>

TEST_CASE("StaticModelGroup drops destroyed instance nodes when a node is added")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto group = scene->CreateChild()->CreateComponent<StaticModelGroup>();
    Node* first = scene->CreateChild();
    Node* second = scene->CreateChild();
    group->AddInstanceNode(first);
    group->AddInstanceNode(second);
    first->Remove();

    Node* third = scene->CreateChild();
    group->AddInstanceNode(third);

    CHECK(group->GetNumInstanceNodes() == 2);
    CHECK(group->GetNodeIDsAttr() == VariantVector{2u, second->GetID(), third->GetID()});
}
