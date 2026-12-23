// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/Octree.h>
#include <Urho3D/Graphics/Zone.h>
#include <Urho3D/Scene/Scene.h>

namespace
{

class UpdateCountingDrawable : public Drawable
{
    URHO3D_OBJECT(UpdateCountingDrawable, Drawable);

public:
    explicit UpdateCountingDrawable(Context* context)
        : Drawable(context, DRAWABLE_GEOMETRY)
    {
        boundingBox_ = {-1.0f, 1.0f};
    }

    void Update(const FrameInfo& frame) override { ++numUpdates_; }

    unsigned numUpdates_{};

protected:
    void OnWorldBoundingBoxUpdate() override { worldBoundingBox_ = boundingBox_.Transformed(node_->GetWorldTransform()); }
};

} // namespace

namespace
{

class DestructionCheckingZone : public Zone
{
public:
    DestructionCheckingZone(Context* context, bool& isDetached)
        : Zone(context)
        , isDetached_(isDetached)
    {
    }
    ~DestructionCheckingZone() override { isDetached_ = GetOctant() == nullptr; }

private:
    bool& isDetached_;
};

} // namespace

TEST_CASE("Scene with a locked Octree detaches its root drawables on destruction")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto scene = MakeShared<Scene>(context);
    auto octree = scene->CreateComponent<Octree>();
    bool isDetached = false;
    auto zone = new DestructionCheckingZone(context, isDetached);
    scene->AddComponent(zone, 0);
    REQUIRE(zone->GetOctant() != nullptr);

    // Renderer locks the Octree between update and render
    octree->SetLocked(true);
    scene = nullptr;
    CHECK(isDetached);
}

TEST_CASE("Octree zone query follows added and removed zones")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto scene = MakeShared<Scene>(context);
    auto octree = scene->CreateComponent<Octree>();
    const auto createZone = [&](float x)
    {
        auto node = scene->CreateChild();
        node->SetPosition({x, 0.0f, 0.0f});
        auto zone = node->CreateComponent<Zone>();
        zone->SetBoundingBox({-1.0f, 1.0f});
        return zone;
    };

    Zone* first = createZone(0.0f);
    Zone* second = createZone(100.0f);
    CHECK(octree->QueryZone({100.0f, 0.0f, 0.0f}, DEFAULT_ZONEMASK).zone_ == second);

    Tests::RunFrame(context, 0.1f);
    FrameInfo frame;
    octree->Update(frame);

    first->Remove();
    CHECK(octree->QueryZone({100.0f, 0.0f, 0.0f}, DEFAULT_ZONEMASK).zone_ == second);
}

TEST_CASE("Octree resize does not queue a drawable twice")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    if (!context->IsReflected<UpdateCountingDrawable>())
        context->AddFactoryReflection<UpdateCountingDrawable>();

    auto scene = MakeShared<Scene>(context);
    auto octree = scene->CreateComponent<Octree>();
    auto node = scene->CreateChild();
    auto drawable = node->CreateComponent<UpdateCountingDrawable>();

    FrameInfo frame;
    octree->Update(frame);
    REQUIRE(drawable->GetOctant() != octree->GetRootOctant());

    node->SetPosition(Vector3::ONE);
    octree->SetSize({-100.0f, 100.0f}, 4);
    drawable->numUpdates_ = 0;
    octree->Update(frame);
    CHECK(drawable->numUpdates_ == 1);
}

TEST_CASE("Drawable of a removed octree queues updates in a new octree")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    if (!context->IsReflected<UpdateCountingDrawable>())
        context->AddFactoryReflection<UpdateCountingDrawable>();

    auto scene = MakeShared<Scene>(context);
    scene->CreateComponent<Octree>();
    auto node = scene->CreateChild();
    auto drawable = node->CreateComponent<UpdateCountingDrawable>();

    scene->RemoveComponent<Octree>();
    auto octree = scene->CreateComponent<Octree>();
    drawable->SetEnabled(false);
    drawable->SetEnabled(true);

    FrameInfo frame;
    octree->Update(frame);
    CHECK(drawable->numUpdates_ == 0);
    node->SetPosition(Vector3::ONE);
    octree->Update(frame);
    CHECK(drawable->numUpdates_ == 1);
}

TEST_CASE("Removed drawables leave the octree update queue")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    if (!context->IsReflected<UpdateCountingDrawable>())
        context->AddFactoryReflection<UpdateCountingDrawable>();

    auto scene = MakeShared<Scene>(context);
    auto octree = scene->CreateComponent<Octree>();
    ea::vector<SharedPtr<UpdateCountingDrawable>> drawables;
    for (unsigned i = 0; i < 4; ++i)
        drawables.emplace_back(scene->CreateChild()->CreateComponent<UpdateCountingDrawable>());

    FrameInfo frame;
    octree->Update(frame);
    for (const auto& drawable : drawables)
    {
        drawable->numUpdates_ = 0;
        drawable->GetNode()->SetPosition(Vector3::ONE);
    }

    // The first removal moves the last entry, which is then removed from its new position
    drawables[0]->Remove();
    drawables[3]->Remove();
    octree->Update(frame);

    CHECK(drawables[0]->numUpdates_ == 0);
    CHECK(drawables[1]->numUpdates_ == 1);
    CHECK(drawables[2]->numUpdates_ == 1);
    CHECK(drawables[3]->numUpdates_ == 0);
}

TEST_CASE("Octree clamps the number of levels")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto octree = scene->CreateComponent<Octree>();

    octree->SetAttribute("Number of Levels", -1);
    octree->ApplyAttributes();
    CHECK(octree->GetNumLevels() == 1);
}
