// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/ReflectionProbe.h>
#include <Urho3D/Graphics/ReflectionProbeData.h>
#include <Urho3D/Scene/Scene.h>

TEST_CASE("Reflection probe priority has precedence over volume")
{
    const ReflectionProbeReference low{nullptr, 0, 1.0f};
    const ReflectionProbeReference high{nullptr, 10, 0.5f};
    const ReflectionProbeReference highLarge{nullptr, 10, 0.8f};

    CHECK(high.IsMoreImportantThan(low));
    CHECK_FALSE(low.IsMoreImportantThan(high));
    CHECK(highLarge.IsMoreImportantThan(high));
    CHECK_FALSE(high.IsMoreImportantThan(highLarge));
}

TEST_CASE("Reflection probe projection box setter updates the probe data")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto probe = scene->CreateChild()->CreateComponent<ReflectionProbe>();
    probe->SetBoxProjectionUsed(true);

    probe->SetProjectionBox({-2.0f, 2.0f});
    CHECK(probe->GetProbeData().projectionBox_.max_ == Vector3::ONE * 2.0f);
}
