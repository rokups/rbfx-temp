// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/LightProbeGroup.h>
#include <Urho3D/Scene/Scene.h>

TEST_CASE("Light probe auto placement uses the world scale")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* parent = scene->CreateChild();
    Node* node = parent->CreateChild();
    auto group = node->CreateComponent<LightProbeGroup>();
    group->SetAutoPlacementStep(1.0f);
    group->SetAutoPlacementEnabled(true);
    REQUIRE(group->GetLightProbes().size() == 8);

    parent->SetScale(4.0f);
    CHECK(group->GetLightProbes().size() == 125);
}
