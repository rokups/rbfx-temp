// Copyright (c) 2023-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/IO/File.h>
#include <Urho3D/IO/FileSystem.h>
#include <Urho3D/IO/MountedDirectory.h>
#include <Urho3D/IO/MemoryBuffer.h>
#include <Urho3D/IO/MountedExternalMemory.h>
#include <Urho3D/IO/VectorBuffer.h>
#include <Urho3D/Resource/Image.h>
#include <Urho3D/Resource/ImageCube.h>
#include <Urho3D/Core/CoreEvents.h>
#include <Urho3D/Core/Timer.h>
#include <Urho3D/IO/VirtualFileSystem.h>
#include <Urho3D/Resource/ResourceCache.h>
#include <Urho3D/Resource/ResourceEvents.h>
#include <Urho3D/Resource/XMLFile.h>

namespace Tests
{

namespace
{

class BlockingResource : public Resource
{
    URHO3D_OBJECT(BlockingResource, Resource);

public:
    using Resource::Resource;

    static inline std::atomic<unsigned> numReady_{};
    static inline std::atomic<bool> unblock_{};

    bool BeginLoad(Deserializer&) override
    {
        const bool isBlocking = GetName().ends_with("blocking");
        while (isBlocking && !unblock_)
            Time::Sleep(1);
        if (!isBlocking)
            ++numReady_;
        return true;
    }
};

/// Queues the background load of the resource that its content names.
class ChainResource : public Resource
{
    URHO3D_OBJECT(ChainResource, Resource);

public:
    using Resource::Resource;

    bool BeginLoad(Deserializer& source) override
    {
        const ea::string dependency = source.ReadString();
        if (!dependency.empty())
            GetSubsystem<ResourceCache>()->BackgroundLoadResource<ChainResource>(dependency, true, this);
        return true;
    }
};

} // namespace

TEST_CASE("ResourceCache finishes ready resources behind unfinished ones")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto resourceCache = context->GetSubsystem<ResourceCache>();
    auto mountPoint = MakeShared<MountedExternalMemory>(context, "memory");
    const MountPointGuard mountPointGuard(mountPoint);
    context->AddFactoryReflection<BlockingResource>();

    // Several ready resources, so that at least one is behind the blocking one in the queue
    static const unsigned numResources = 16;
    for (unsigned i = 0; i < numResources; ++i)
    {
        const ea::string name = Format("background/{}", i);
        mountPoint->LinkMemory(name, "x");
        resourceCache->BackgroundLoadResource<BlockingResource>("memory://" + name);
    }
    while (BlockingResource::numReady_ < numResources)
        Time::Sleep(1);
    mountPoint->LinkMemory("background/blocking", "x");
    resourceCache->BackgroundLoadResource<BlockingResource>("memory://background/blocking");

    for (unsigned i = 0; i < 100 && resourceCache->GetNumBackgroundLoadResources() > 1; ++i)
    {
        Time::Sleep(1);
        resourceCache->SendEvent(E_BEGINFRAME);
    }
    CHECK(resourceCache->GetNumBackgroundLoadResources() == 1);

    BlockingResource::unblock_ = true;
    CHECK(resourceCache->GetResource<BlockingResource>("memory://background/blocking"));

    resourceCache->ReleaseResources(BlockingResource::GetTypeStatic(), true);
    context->RemoveReflection<BlockingResource>();
}

TEST_CASE("ResourceCache loads resources from memory")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto vfs = context->GetSubsystem<VirtualFileSystem>();
    vfs->SetWatching(true);
    const auto resourceCache = context->GetSubsystem<ResourceCache>();
    auto mountPoint = MakeShared<MountedExternalMemory>(context, "memory");
    const MountPointGuard mountPointGuard(mountPoint);

    mountPoint->LinkMemory("path/to/file.xml", "<material/>");

    auto xmlFile = resourceCache->GetResource<XMLFile>("memory://path/to/file.xml");
    REQUIRE(xmlFile);
    CHECK(xmlFile->GetRoot().GetName() == "material");

    mountPoint->LinkMemory("path/to/file.xml", "<something_else/>");
    mountPoint->SendFileChangedEvent("path/to/file.xml");

    xmlFile = resourceCache->GetResource<XMLFile>("memory://path/to/file.xml");
    REQUIRE(xmlFile);
    CHECK(xmlFile->GetRoot().GetName() == "something_else");
}

TEST_CASE("Background loaded resource has an absolute file name")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto resourceCache = context->GetSubsystem<ResourceCache>();
    const auto fileSystem = context->GetSubsystem<FileSystem>();
    const TemporaryDir dir{context, fileSystem->GetTemporaryDir() + "rbfx-tests-background"};
    auto mountPoint = MakeShared<MountedDirectory>(context, dir.GetPath(), "temp");
    const MountPointGuard mountPointGuard(mountPoint);

    File file(context, dir.GetPath() + "file.xml", FILE_WRITE);
    file.WriteString("<material/>");
    file.Close();

    resourceCache->BackgroundLoadResource<XMLFile>("temp://file.xml");
    const auto xmlFile = resourceCache->GetResource<XMLFile>("temp://file.xml");
    REQUIRE(xmlFile);
    CHECK(xmlFile->GetAbsoluteFileName() == dir.GetPath() + "file.xml");

    resourceCache->ReleaseResource<XMLFile>("temp://file.xml", true);
}

TEST_CASE("ResourceCache memory use is above 4 GB and follows the resources")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto resourceCache = context->GetSubsystem<ResourceCache>();
    const StringHash type = BlockingResource::GetTypeStatic();

    for (const char* name : {"large/0", "large/1"})
    {
        auto resource = MakeShared<BlockingResource>(context);
        resource->SetName(name);
        resource->SetMemoryUse(0x90000000u);
        resourceCache->AddManualResource(resource);
    }
    CHECK(resourceCache->GetMemoryUse(type) == 0x120000000ull);

    // Resources may change their size after they are added
    resourceCache->GetResource<BlockingResource>("large/0")->SetMemoryUse(1);
    CHECK(resourceCache->GetMemoryUse(type) == 0x90000001ull);

    resourceCache->SetMemoryBudget(type, 100);
    // Only resources unused for some time are removed
    Time::Sleep(5);
    auto small = MakeShared<BlockingResource>(context);
    small->SetName("large/2");
    small->SetMemoryUse(1);
    resourceCache->AddManualResource(small);
    CHECK(resourceCache->GetMemoryUse(type) <= 100);

    resourceCache->SetMemoryBudget(type, 0);
    resourceCache->ReleaseResources(type, true);
}

TEST_CASE("XML files with cyclic inheritance fail to load")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto resourceCache = context->GetSubsystem<ResourceCache>();
    auto mountPoint = MakeShared<MountedExternalMemory>(context, "memory");
    const MountPointGuard mountPointGuard(mountPoint);
    mountPoint->LinkMemory("cycle/a.xml", "<root inherit=\"memory://cycle/b.xml\"/>");
    mountPoint->LinkMemory("cycle/b.xml", "<root inherit=\"memory://cycle/a.xml\"/>");

    CHECK_FALSE(resourceCache->GetResource<XMLFile>("memory://cycle/a.xml"));
    CHECK_FALSE(resourceCache->GetTempResource<XMLFile>("memory://cycle/a.xml"));
}

TEST_CASE("Cube from one image reloads when the image changes")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    context->GetSubsystem<VirtualFileSystem>()->SetWatching(true);
    const auto resourceCache = context->GetSubsystem<ResourceCache>();
    auto mountPoint = MakeShared<MountedExternalMemory>(context, "memory");
    const MountPointGuard mountPointGuard(mountPoint);

    const auto makeImage = [&](int height)
    {
        Image image(context);
        image.SetSize(6 * height, height, 4);
        image.Clear(Color::WHITE);
        VectorBuffer buffer;
        image.Save(buffer);
        return buffer.GetBuffer();
    };

    const auto first = makeImage(1);
    const auto second = makeImage(2);
    mountPoint->LinkMemory("cube/image.png", MemoryBuffer(first));
    mountPoint->LinkMemory("cube/cube.xml", "<cubemap><image name=\"memory://cube/image.png\"/></cubemap>");

    const auto cube = resourceCache->GetResource<ImageCube>("memory://cube/cube.xml");
    REQUIRE(cube);
    CHECK(cube->GetImage(FACE_POSITIVE_X)->GetWidth() == 1);

    mountPoint->LinkMemory("cube/image.png", MemoryBuffer(second));
    mountPoint->SendFileChangedEvent("cube/image.png");
    CHECK(cube->GetImage(FACE_POSITIVE_X)->GetWidth() == 2);

    resourceCache->ReleaseResource<ImageCube>("memory://cube/cube.xml", true);
}

TEST_CASE("Cube with fewer than six faces fails to load")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    Image image(context);
    REQUIRE(image.SetSize(1, 1, 4));
    VectorBuffer png;
    REQUIRE(image.Save(png));

    const auto resourceCache = context->GetSubsystem<ResourceCache>();
    auto mountPoint = MakeShared<MountedExternalMemory>(context, "memory");
    const MountPointGuard mountPointGuard(mountPoint);
    mountPoint->LinkMemory("faces/image.png", MemoryBuffer(png.GetBuffer()));
    const ea::string xml = "<cubemap><face name=\"memory://faces/image.png\"/></cubemap>";

    ImageCube cube(context);
    MemoryBuffer source(xml);
    CHECK_FALSE(cube.Load(source));
}

TEST_CASE("ResourceCache loads resources with dependencies in background")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto resourceCache = context->GetSubsystem<ResourceCache>();
    auto mountPoint = MakeShared<MountedExternalMemory>(context, "memory");
    const MountPointGuard mountPointGuard(mountPoint);
    context->AddFactoryReflection<ChainResource>();

    mountPoint->LinkMemory("chain/parent", "memory://chain/child");
    mountPoint->LinkMemory("chain/child", "");
    mountPoint->LinkMemory("chain/broken", "memory://chain/missing");
    mountPoint->LinkMemory("chain/sync", "memory://chain/child");

    ea::unordered_map<ea::string, bool> loaded;
    auto listener = MakeShared<BlockingResource>(context);
    listener->SubscribeToEvent(resourceCache, E_RESOURCEBACKGROUNDLOADED, [&](VariantMap& eventData)
    {
        using namespace ResourceBackgroundLoaded;
        loaded[eventData[P_RESOURCENAME].GetString()] = eventData[P_SUCCESS].GetBool();
    });

    for (const char* name : {"memory://chain/parent", "memory://chain/broken", "memory://chain/sync"})
        CHECK(resourceCache->BackgroundLoadResource<ChainResource>(name));
    // A blocking request during the background load returns the same resource
    CHECK(resourceCache->GetResource<ChainResource>("memory://chain/sync"));

    for (unsigned i = 0; i < 1000 && resourceCache->GetNumBackgroundLoadResources() > 0; ++i)
    {
        Time::Sleep(1);
        resourceCache->SendEvent(E_BEGINFRAME);
    }

    CHECK(resourceCache->GetNumBackgroundLoadResources() == 0);
    CHECK(loaded.size() == 5);
    CHECK(loaded["memory://chain/parent"]);
    CHECK(loaded["memory://chain/child"]);
    CHECK(loaded["memory://chain/broken"]);
    CHECK(loaded["memory://chain/sync"]);
    CHECK_FALSE(loaded["memory://chain/missing"]);
    CHECK(resourceCache->GetExistingResource<ChainResource>("memory://chain/parent"));
    CHECK_FALSE(resourceCache->GetExistingResource<ChainResource>("memory://chain/missing"));

    resourceCache->ReleaseResources(ChainResource::GetTypeStatic(), true);
    context->RemoveReflection<ChainResource>();
}

} // namespace Tests

TEST_CASE("ResourceCache scan with a final slash lists manual resources")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto resourceCache = context->GetSubsystem<ResourceCache>();

    auto resource = MakeShared<XMLFile>(context);
    resource->SetName("ManualScan/File.xml");
    REQUIRE(resourceCache->AddManualResource(resource));

    ea::vector<ea::string> result;
    resourceCache->Scan(result, "ManualScan/", "*.xml", SCAN_FILES);
    CHECK(result == ea::vector<ea::string>{"File.xml"});

    resourceCache->ReleaseResource("ManualScan/File.xml", true);
}
