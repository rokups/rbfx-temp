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

TEST_CASE("StaticModelGroup limits the instance count that has no node IDs")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto group = MakeShared<StaticModelGroup>(context);

    group->SetNodeIDsAttr({1000000u});
    CHECK(group->GetNodeIDsAttr().size() <= 1025);

    // The editor adds slots with a larger count
    group->SetNodeIDsAttr({3u, 5u});
    CHECK(group->GetNodeIDsAttr() == VariantVector{3u, 5u, 0u, 0u});

    group->SetNodeIDsAttr({0u});
    CHECK(group->GetNodeIDsAttr() == VariantVector{0u});
}
