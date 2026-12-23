// Copyright (c) 2023-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/IO/MountedExternalMemory.h>
#include <Urho3D/Core/CoreEvents.h>
#include <Urho3D/Core/Timer.h>
#include <Urho3D/IO/VirtualFileSystem.h>
#include <Urho3D/Resource/ResourceCache.h>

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

} // namespace Tests
