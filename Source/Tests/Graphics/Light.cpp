// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Light.h>
#include <Urho3D/Scene/Scene.h>

TEST_CASE("Light near/far ratio attribute is clamped")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto light = MakeShared<Light>(context);

    light->SetAttribute("Near/Farclip Ratio", 2.0f);
    CHECK(light->GetShadowNearFarRatio() == 0.5f);
    light->SetAttribute("Near/Farclip Ratio", -1.0f);
    CHECK(light->GetShadowNearFarRatio() == 0.0f);
}

TEST_CASE("Spot light with zero FOV has finite cutoff parameters")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto light = MakeShared<Light>(context);
    light->SetLightType(LIGHT_SPOT);
    light->SetFov(0.0f);

    CHECK(std::isfinite(light->GetCutoffParams().second));
}
