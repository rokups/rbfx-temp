// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/DebugRenderer.h>
#include <Urho3D/IO/File.h>
#include <Urho3D/IO/FileSystem.h>
#include <Urho3D/IO/MemoryBuffer.h>
#include <Urho3D/IO/VirtualFileSystem.h>
#include <Urho3D/Resource/Image.h>
#include <Urho3D/Resource/ResourceCache.h>
#include <Urho3D/Resource/ResourceEvents.h>
#include <Urho3D/Scene/Scene.h>
#include <Urho3D/Urho2D/StaticSprite2D.h>
#include <Urho3D/Urho2D/TileMap2D.h>
#include <Urho3D/Urho2D/TileMapLayer2D.h>
#include <Urho3D/Urho2D/TmxFile2D.h>

using namespace Urho3D;

namespace
{

/// Load a TMX map from memory. Aster.png is the tile set, so the tiles are 32x32 pixels.
bool LoadTmx(TmxFile2D* tmxFile, const ea::string& layers, const char* orientation = "orthogonal", int width = 2,
    int height = 2)
{
    const ea::string data = Format(
        "<map version='1.0' orientation='{}' width='{}' height='{}' tilewidth='32' tileheight='32'>"
        "<tileset firstgid='1' tilewidth='32' tileheight='32'><image source='Aster.png' width='32' height='32'/></tileset>"
        "{}</map>",
        orientation, width, height, layers);

    tmxFile->SetName("Urho2D/Test.tmx");
    MemoryBuffer buffer(data.data(), data.size());
    buffer.SetName(tmxFile->GetName());
    return tmxFile->Load(buffer);
}

const char* const tileLayer = "<layer name='tiles' width='2' height='2'><data encoding='csv'>1,1,1,1</data></layer>";

} // namespace

TEST_CASE("TileMap2D keeps the layer components on reload")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto tmxFile = MakeShared<TmxFile2D>(context);
    REQUIRE(LoadTmx(tmxFile, tileLayer));

    auto scene = MakeShared<Scene>(context);
    auto tileMap = scene->CreateChild()->CreateComponent<TileMap2D>();
    tileMap->SetTmxFile(tmxFile);
    TileMapLayer2D* layer = tileMap->GetLayer(0);
    REQUIRE(layer);

    tmxFile->SendEvent(E_RELOADSTARTED);
    REQUIRE(LoadTmx(tmxFile, "<layer name='other' width='2' height='1'><data encoding='csv'>0,1</data></layer>"));
    tmxFile->SendEvent(E_RELOADFINISHED);

    REQUIRE(tileMap->GetNumLayers() == 1);
    CHECK(tileMap->GetLayer(0) == layer);
    CHECK(layer->GetHeight() == 1);
    CHECK(layer->GetNode()->GetName() == "other");
    CHECK(layer->GetTileNode(1, 0));
    CHECK(layer->GetNode()->GetNumChildren() == 1);
}

TEST_CASE("Tiles of a large map stay in their layer")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto tmxFile = MakeShared<TmxFile2D>(context);
    ea::string data;
    for (int i = 0; i < 300 * 300 - 1; ++i)
        data += "0,";
    REQUIRE(LoadTmx(tmxFile, "<layer name='tiles' width='300' height='300'><data encoding='csv'>" + data + "1</data></layer>",
        "orthogonal", 300, 300));

    auto scene = MakeShared<Scene>(context);
    auto tileMap = scene->CreateChild()->CreateComponent<TileMap2D>();
    tileMap->SetTmxFile(tmxFile);
    Node* tileNode = tileMap->GetLayer(0)->GetTileNode(299, 299);
    REQUIRE(tileNode);
    CHECK(tileNode->GetComponent<StaticSprite2D>()->GetOrderInLayer() == 65535);
}

TEST_CASE("Debug draw of a polygon without points ends")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto tmxFile = MakeShared<TmxFile2D>(context);
    REQUIRE(LoadTmx(tmxFile, "<objectgroup name='objects'><object x='0' y='0'><polygon points='0,0'/></object></objectgroup>"));

    auto scene = MakeShared<Scene>(context);
    auto debug = scene->CreateComponent<DebugRenderer>();
    auto tileMap = scene->CreateChild()->CreateComponent<TileMap2D>();
    tileMap->SetTmxFile(tmxFile);
    tileMap->DrawDebugGeometry(debug, false);
}

TEST_CASE("Removal of TileMap2D removes the tiles")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto tmxFile = MakeShared<TmxFile2D>(context);
    REQUIRE(LoadTmx(tmxFile, tileLayer));

    auto scene = MakeShared<Scene>(context);
    Node* node = scene->CreateChild();
    auto tileMap = node->CreateComponent<TileMap2D>();
    tileMap->SetTmxFile(tmxFile);
    CHECK(node->GetNumChildren() == 1);

    const SharedPtr<TileMap2D> holder(tileMap);
    node->RemoveComponent(tileMap);
    CHECK(node->GetNumChildren() == 0);

    // A reload of the file does not need the node.
    tmxFile->SendEvent(E_RELOADSTARTED);
    tmxFile->SendEvent(E_RELOADFINISHED);
    CHECK(node->GetNumChildren() == 0);
}

TEST_CASE("Flipped tile stays in its cell")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto tmxFile = MakeShared<TmxFile2D>(context);
    // Tile 1 with the horizontal and vertical flip bits.
    REQUIRE(LoadTmx(tmxFile, "<layer name='tiles' width='1' height='1'><data encoding='csv'>3221225473</data></layer>",
        "orthogonal", 1, 1));

    auto scene = MakeShared<Scene>(context);
    auto tileMap = scene->CreateChild()->CreateComponent<TileMap2D>();
    tileMap->SetTmxFile(tmxFile);
    Node* tileNode = tileMap->GetLayer(0)->GetTileNode(0, 0);
    REQUIRE(tileNode);

    const auto& vertices = tileNode->GetComponent<StaticSprite2D>()->GetSourceBatches()[0].vertices_;
    CHECK(vertices[0].position_.Equals(Vector3::ZERO));
    CHECK(vertices[2].position_.Equals(Vector3(0.32f, 0.32f, 0.0f)));
}

TEST_CASE("Tile object without size has the size of its sprite")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto tmxFile = MakeShared<TmxFile2D>(context);
    REQUIRE(LoadTmx(tmxFile, "<objectgroup name='objects'><object gid='1' x='0' y='32'/></objectgroup>"));

    const auto group = static_cast<const TmxObjectGroup2D*>(tmxFile->GetLayer(0));
    CHECK(group->GetObject(0)->GetSize().Equals(Vector2(0.32f, 0.32f)));
}

TEST_CASE("Image path of a TSX file is relative to the TSX file")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto fileSystem = context->GetSubsystem<FileSystem>();

    const TemporaryDir dir(context, fileSystem->GetTemporaryDir() + "TsxPathTest");
    REQUIRE(fileSystem->CreateDir(dir.GetPath() + "Sets"));
    Image image(context);
    image.SetSize(32, 32, 4);
    REQUIRE(image.SavePNG(dir.GetPath() + "Sets/TsxTiles.png"));
    File tsx(context, dir.GetPath() + "Sets/Set.tsx", FILE_WRITE);
    tsx.WriteLine("<tileset tilewidth='32' tileheight='32'>"
        "<image source='TsxTiles.png' width='32' height='32'/></tileset>");
    tsx.Close();
    auto vfs = context->GetSubsystem<VirtualFileSystem>();
    MountPoint* mountPoint = vfs->MountDir(dir.GetPath());

    const ea::string data = "<map version='1.0' orientation='orthogonal' width='1' height='1' tilewidth='32' "
        "tileheight='32'><tileset firstgid='1' source='Sets/Set.tsx'/></map>";
    MemoryBuffer buffer(data.data(), data.size());
    buffer.SetName("TsxTest.tmx");
    CHECK(MakeShared<TmxFile2D>(context)->Load(buffer));

    // A path relative to the TMX file still works.
    File oldTsx(context, dir.GetPath() + "Sets/Old.tsx", FILE_WRITE);
    oldTsx.WriteLine("<tileset tilewidth='32' tileheight='32'>"
        "<image source='Sets/TsxTiles.png' width='32' height='32'/></tileset>");
    oldTsx.Close();
    const ea::string oldData = data.replaced("Set.tsx", "Old.tsx");
    MemoryBuffer oldBuffer(oldData.data(), oldData.size());
    oldBuffer.SetName("TsxTest.tmx");
    CHECK(MakeShared<TmxFile2D>(context)->Load(oldBuffer));

    vfs->Unmount(mountPoint);
}

TEST_CASE("Damaged TMX data fails to load")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto load = [&](const ea::string& layers) { return LoadTmx(MakeShared<TmxFile2D>(context), layers); };

    CHECK(load(tileLayer));
    CHECK_FALSE(load("<layer width='2' height='2'><data encoding='csv'>1,1,1</data></layer>"));
    CHECK_FALSE(load("<layer width='2' height='2'><data encoding='base64'>AQAAAA==</data></layer>"));
    CHECK_FALSE(load("<layer width='2' height='2'><data encoding='base64'></data></layer>"));
    CHECK_FALSE(load("<layer width='-1' height='2'><data encoding='csv'>1</data></layer>"));
    CHECK_FALSE(load("<tileset firstgid='2' tilewidth='0' tileheight='32'>"
        "<image source='Aster.png' width='32' height='32'/></tileset>"));
}
