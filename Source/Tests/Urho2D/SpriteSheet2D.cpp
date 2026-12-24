// Copyright (c) 2023-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Resource/ResourceCache.h>
#include <Urho3D/IO/MemoryBuffer.h>
#include <Urho3D/IO/VectorBuffer.h>
#include <Urho3D/Urho2D/SpriteSheet2D.h>
#include <Urho3D/Urho2D/Sprite2D.h>
#include <Urho3D/Graphics/Texture2D.h>

using namespace Urho3D;

TEST_CASE("Serialize SpriteSheet2D")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto spriteSheet = context->GetSubsystem<ResourceCache>()->GetResource<SpriteSheet2D>("Urho2D/Orc/Orc.xml");
    REQUIRE(spriteSheet);
    REQUIRE(!spriteSheet->GetSpriteMapping().empty());

    VectorBuffer data;
    data.SetName(spriteSheet->GetName());
    spriteSheet->Save(data);
    REQUIRE(data.GetSize() != 0);
    data.Seek(0);

    auto spriteSheet2 = MakeShared<SpriteSheet2D>(context);
    spriteSheet2->SetAbsoluteFileName(spriteSheet->GetAbsoluteFileName());
    spriteSheet2->SetName(spriteSheet->GetName());
    spriteSheet2->Load(data);
    for (auto& spriteKV: spriteSheet->GetSpriteMapping())
    {
        auto sprite = spriteSheet2->GetSprite(spriteKV.first);
        REQUIRE(sprite);
        CHECK(sprite->GetRectangle() == spriteKV.second->GetRectangle());
        CHECK(sprite->GetOffset() == spriteKV.second->GetOffset());
        CHECK(sprite->GetHotSpot().Equals(spriteKV.second->GetHotSpot()));
    }
}

TEST_CASE("Hotspot evaluation SpriteSheet2D")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto orcSheet = context->GetSubsystem<ResourceCache>()->GetResource<SpriteSheet2D>("Urho2D/Orc/Orc.xml");

    auto spriteSheet = MakeShared<SpriteSheet2D>(context);
    spriteSheet->SetAbsoluteFileName(orcSheet->GetAbsoluteFileName());
    spriteSheet->SetName(orcSheet->GetName());
    spriteSheet->SetTexture(orcSheet->GetTexture());
    spriteSheet->DefineSprite("bla", IntRect(1, 2, 100, 200), Vector2(0.29798f, 0.10101f), IntVector2(10, 20));
    VectorBuffer data;
    data.SetName(spriteSheet->GetName());
    spriteSheet->Save(data);
    data.Seek(0);
    ea::string xml((const char*)data.GetData(), data.GetSize());

    auto spriteSheet2 = MakeShared<SpriteSheet2D>(context);
    spriteSheet2->SetAbsoluteFileName(spriteSheet->GetAbsoluteFileName());
    spriteSheet2->SetName(spriteSheet->GetName());
    spriteSheet2->Load(data);
    for (auto& spriteKV : spriteSheet->GetSpriteMapping())
    {
        auto sprite = spriteSheet2->GetSprite(spriteKV.first);
        REQUIRE(sprite);
        CHECK(sprite->GetRectangle() == spriteKV.second->GetRectangle());
        CHECK(sprite->GetOffset() == spriteKV.second->GetOffset());
        CHECK(sprite->GetHotSpot().Equals(spriteKV.second->GetHotSpot()));
    }
}

namespace
{

/// Load a plist sprite sheet with one frame. The frame is 40x20 pixels.
SharedPtr<SpriteSheet2D> LoadPList(Context* context, const char* sourceColorRect, const char* sourceSize)
{
    const ea::string data = Format("<plist><dict>"
        "<key>frames</key><dict><key>frame.png</key><dict>"
        "<key>frame</key><string>{{{{0,0}},{{40,20}}}}</string>"
        "<key>sourceColorRect</key><string>{}</string>"
        "<key>sourceSize</key><string>{}</string>"
        "</dict></dict>"
        "<key>metadata</key><dict><key>realTextureFileName</key><string>Aster.png</string></dict>"
        "</dict></plist>", sourceColorRect, sourceSize);

    auto spriteSheet = MakeShared<SpriteSheet2D>(context);
    spriteSheet->SetName("Urho2D/Test.plist");
    MemoryBuffer buffer(data.data(), data.size());
    buffer.SetName(spriteSheet->GetName());
    return spriteSheet->Load(buffer) ? spriteSheet : nullptr;
}

} // namespace

TEST_CASE("Load plist SpriteSheet2D")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto spriteSheet = LoadPList(context, "{{0,0},{40,20}}", "{40,20}");
    REQUIRE(spriteSheet);
    Sprite2D* sprite = spriteSheet->GetSprite("frame");
    REQUIRE(sprite);
    CHECK(sprite->GetRectangle() == IntRect(0, 0, 40, 20));
    CHECK(sprite->GetHotSpot().Equals(Vector2(0.5f, 0.5f)));

    const ea::string noMetadata = "<plist><dict></dict></plist>";
    MemoryBuffer buffer(noMetadata.data(), noMetadata.size());
    buffer.SetName("Urho2D/Test.plist");
    CHECK_FALSE(MakeShared<SpriteSheet2D>(context)->Load(buffer));
}

TEST_CASE("Trim of one side of a plist sprite moves the hot spot")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    // 10 pixels are trimmed on the left side only.
    auto left = LoadPList(context, "{{10,0},{40,20}}", "{50,20}");
    REQUIRE(left);
    CHECK(left->GetSprite("frame")->GetHotSpot().Equals(Vector2(0.375f, 0.5f)));

    // 10 pixels are trimmed on the right side only.
    auto right = LoadPList(context, "{{0,0},{40,20}}", "{50,20}");
    REQUIRE(right);
    CHECK(right->GetSprite("frame")->GetHotSpot().Equals(Vector2(0.625f, 0.5f)));
}

TEST_CASE("Load JSON SpriteSheet2D")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const ea::string data = R"({"imagePath": "Aster.png",)"
        R"( "subtextures": [{"name": "frame", "x": 1, "y": 2, "width": 10, "height": 20}]})";

    auto spriteSheet = MakeShared<SpriteSheet2D>(context);
    spriteSheet->SetName("Urho2D/Test.json");
    MemoryBuffer buffer(data.data(), data.size());
    buffer.SetName(spriteSheet->GetName());
    REQUIRE(spriteSheet->Load(buffer));

    REQUIRE(spriteSheet->GetSprite("frame"));
    CHECK(spriteSheet->GetSprite("frame")->GetRectangle() == IntRect(1, 2, 11, 22));
}
