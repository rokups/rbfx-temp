// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Core/CoreEvents.h>
#include <Urho3D/Graphics/Material.h>
#include <Urho3D/Graphics/OutlineGroup.h>
#include <Urho3D/Graphics/Texture2D.h>
#include <Urho3D/Resource/ResourceCache.h>
#include <Urho3D/Resource/XMLFile.h>
#include <Urho3D/Scene/Scene.h>
#include <Urho3D/Scene/ValueAnimation.h>

TEST_CASE("Material enables specular for a color value")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto material = MakeShared<Material>(context);
    const unsigned oldHash = material->GetPipelineStateHash();

    material->SetShaderParameter("MatSpecColor", Color::WHITE);
    CHECK(material->GetPipelineStateHash() != oldHash);
}

TEST_CASE("Material copy animates its own parameters")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto material = MakeShared<Material>(context);
    auto animation = MakeShared<ValueAnimation>(context);
    animation->SetKeyFrame(0.0f, 0.0f);
    animation->SetKeyFrame(2.0f, 2.0f);
    material->SetShaderParameterAnimation("Roughness", animation);

    auto clone = material->Clone();
    CHECK(clone->GetShaderParameterAnimation("Roughness") == animation);

    VariantMap eventData;
    eventData[Update::P_TIMESTEP] = 0.5f;
    clone->SendEvent(E_UPDATE, eventData);
    CHECK(clone->GetShaderParameter("Roughness") == Variant(0.5f));
    CHECK(material->GetShaderParameter("Roughness") == Variant(0.5f));

    auto scene = MakeShared<Scene>(context);
    auto outline = scene->CreateComponent<OutlineGroup>()->GetOutlineMaterial(material);
    CHECK(outline->GetShaderParameterAnimation("Roughness") == nullptr);

    clone->CopyFrom(MakeShared<Material>(context));
    CHECK(clone->GetShaderParameterAnimation("Roughness") == nullptr);
}

TEST_CASE("Material converts only a number to a texture unit")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto texture = MakeShared<Texture2D>(context);
    texture->SetName("Textures/TextureUnitTest.png");
    context->GetSubsystem<ResourceCache>()->AddManualResource(texture);

    const ea::pair<const char*, const char*> units[] = {{"1", "Normal"}, {"Normal", "Normal"}, {"ab", "ab"}};
    for (const auto& [unit, slot] : units)
    {
        auto file = MakeShared<XMLFile>(context);
        REQUIRE(file->FromString(
            Format("<material><texture unit=\"{}\" name=\"Textures/TextureUnitTest.png\"/></material>", unit)));
        auto material = MakeShared<Material>(context);
        REQUIRE(material->Load(file->GetRoot()));

        CHECK(material->GetTexture(slot) == texture);
    }

    context->GetSubsystem<ResourceCache>()->ReleaseResource(texture->GetName(), true);
}
