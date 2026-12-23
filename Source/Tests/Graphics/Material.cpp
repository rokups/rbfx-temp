// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Material.h>

TEST_CASE("Material enables specular for a color value")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto material = MakeShared<Material>(context);
    const unsigned oldHash = material->GetPipelineStateHash();

    material->SetShaderParameter("MatSpecColor", Color::WHITE);
    CHECK(material->GetPipelineStateHash() != oldHash);
}
