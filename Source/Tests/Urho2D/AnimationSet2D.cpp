// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/IO/MemoryBuffer.h>
#include <Urho3D/Scene/Scene.h>
#include <Urho3D/Urho2D/AnimatedSprite2D.h>
#include <Urho3D/Urho2D/AnimationSet2D.h>

using namespace Urho3D;

namespace
{

/// Load a Spriter file from memory. File 0 of folder 0 is Aster.png.
bool LoadScml(AnimationSet2D* animationSet, const ea::string& entities)
{
    const ea::string data = "<spriter_data scml_version='1.0'>"
        "<folder id='0'><file id='0' name='Aster.png' width='32' height='32' pivot_x='0' pivot_y='1'/></folder>"
        + entities + "</spriter_data>";

    animationSet->SetName("Urho2D/Test.scml");
    MemoryBuffer buffer(data.data(), data.size());
    buffer.SetName(animationSet->GetName());
    return animationSet->Load(buffer);
}

/// Return an entity with one animation that has the given object ref.
ea::string Entity(int id, const char* entityName, const char* animationName, const char* objectRef)
{
    return Format("<entity id='{}' name='{}'><animation id='0' name='{}' length='1000'>"
        "<mainline><key id='0'>{}</key></mainline>"
        "<timeline id='0' name='part'><key id='0'><object folder='0' file='0'/></key></timeline>"
        "</animation></entity>", id, entityName, animationName, objectRef);
}

} // namespace

TEST_CASE("AnimationSet2D rejects invalid Spriter indices")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto animationSet = MakeShared<AnimationSet2D>(context);

    CHECK(LoadScml(animationSet, Entity(0, "a", "idle", "<object_ref id='0' timeline='0' key='0'/>")));
    CHECK_FALSE(LoadScml(animationSet, Entity(0, "a", "idle", "<object_ref id='0' timeline='1' key='0'/>")));
    CHECK_FALSE(LoadScml(animationSet, Entity(0, "a", "idle", "<object_ref id='0' timeline='0' key='-1'/>")));
    CHECK_FALSE(LoadScml(animationSet, Entity(0, "a", "idle", "<object_ref id='0' parent='0' timeline='0' key='0'/>")));
    CHECK_FALSE(LoadScml(animationSet, Entity(0, "a", "idle", "<bone_ref id='0' timeline='0' key='0'/>")));
    CHECK_FALSE(LoadScml(animationSet, "<entity id='0' name='a'><animation id='0' name='idle'/></entity>"));
}

TEST_CASE("AnimatedSprite2D plays an animation of the second entity")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto animationSet = MakeShared<AnimationSet2D>(context);
    const ea::string ref = "<object_ref id='0' timeline='0' key='0'/>";
    REQUIRE(LoadScml(animationSet, Entity(0, "a", "idle", ref.c_str()) + Entity(1, "b", "walk", ref.c_str())));

    auto scene = MakeShared<Scene>(context);
    auto sprite = scene->CreateChild()->CreateComponent<AnimatedSprite2D>();
    sprite->SetAnimationSet(animationSet);
    sprite->SetEntity("b");
    sprite->SetAnimation("walk");

    CHECK(sprite->GetSourceBatches()[0].vertices_.size() == 4);
}

TEST_CASE("Change of the animation set drops the old entity and vertices")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const ea::string ref = "<object_ref id='0' timeline='0' key='0'/>";
    auto first = MakeShared<AnimationSet2D>(context);
    REQUIRE(LoadScml(first, Entity(0, "a", "idle", ref.c_str())));
    auto second = MakeShared<AnimationSet2D>(context);
    REQUIRE(LoadScml(second, Entity(0, "b", "idle", ref.c_str())));

    auto scene = MakeShared<Scene>(context);
    auto sprite = scene->CreateChild()->CreateComponent<AnimatedSprite2D>();
    sprite->SetAnimationSet(first);
    sprite->SetAnimation("idle");
    sprite->SetAnimationSet(second);
    CHECK(sprite->GetEntity() == "b");

    sprite->SetAnimation("idle");
    CHECK(sprite->GetSourceBatches()[0].vertices_.size() == 4);
    sprite->SetAnimationSet(nullptr);
    CHECK(sprite->GetSourceBatches()[0].vertices_.empty());
}

TEST_CASE("Missing Spriter sprite does not hide the other parts")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto animationSet = MakeShared<AnimationSet2D>(context);
    REQUIRE(LoadScml(animationSet, "<entity id='0' name='a'><animation id='0' name='idle' length='1000'>"
        "<mainline><key id='0'><object_ref id='0' timeline='0' key='0'/><object_ref id='1' timeline='1' key='0'/>"
        "</key></mainline>"
        "<timeline id='0'><key id='0'><object folder='0' file='7'/></key></timeline>"
        "<timeline id='1'><key id='0'><object folder='0' file='0'/></key></timeline>"
        "</animation></entity>"));

    auto scene = MakeShared<Scene>(context);
    auto sprite = scene->CreateChild()->CreateComponent<AnimatedSprite2D>();
    sprite->SetAnimationSet(animationSet);
    sprite->SetAnimation("idle");

    CHECK(sprite->GetSourceBatches()[0].vertices_.size() == 4);
}
