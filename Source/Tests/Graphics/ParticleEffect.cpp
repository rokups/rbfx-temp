// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/ParticleEffect.h>
#include <Urho3D/Resource/XMLFile.h>

TEST_CASE("ParticleEffect limits the emission rate of a file")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto xml = MakeShared<XMLFile>(context);
    REQUIRE(xml->FromString("<particleeffect><emissionrate min=\"0\" max=\"-10\"/></particleeffect>"));

    auto effect = MakeShared<ParticleEffect>(context);
    REQUIRE(effect->Load(xml->GetRoot()));

    CHECK(effect->GetMinEmissionRate() > 0.0f);
    CHECK(effect->GetMaxEmissionRate() > 0.0f);
}

TEST_CASE("ParticleEffect ignores the removal of a frame that does not exist")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto effect = MakeShared<ParticleEffect>(context);
    effect->SetNumColorFrames(0);

    effect->RemoveColorFrame(0);
    effect->RemoveTextureFrame(0);
    CHECK(effect->GetNumColorFrames() == 0);
    CHECK(effect->GetNumTextureFrames() == 0);

    effect->SetNumColorFrames(2);
    effect->RemoveColorFrame(5);
    CHECK(effect->GetNumColorFrames() == 2);
}

TEST_CASE("Texture frames with different times are not equal")
{
    TextureFrame lhs;
    TextureFrame rhs;
    rhs.time_ = 1.0f;

    CHECK(lhs != rhs);
}
