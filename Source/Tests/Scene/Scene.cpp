// Copyright (c) 2017-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"
#include "../SceneUtils.h"

#include <Urho3D/Graphics/StaticModel.h>
#include <Urho3D/IO/File.h>
#include <Urho3D/IO/FileSystem.h>
#include <Urho3D/IO/MemoryBuffer.h>
#include <Urho3D/IO/MountedExternalMemory.h>
#include <Urho3D/IO/VectorBuffer.h>
#include <Urho3D/Resource/JSONFile.h>
#include <Urho3D/Physics/PhysicsEvents.h>
#include <Urho3D/Scene/LogicComponent.h>
#include <Urho3D/Scene/SceneEvents.h>
#include <Urho3D/Scene/ObjectAnimation.h>
#include <Urho3D/Resource/XMLFile.h>
#include <Urho3D/Scene/SceneResource.h>
#include <Urho3D/Scene/SplinePath.h>
#include <Urho3D/Scene/ValueAnimation.h>
#include <Urho3D/UI/UIElement.h>
#include <Urho3D/Utility/PackedSceneData.h>

TEST_CASE("Scene lookup")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);

    auto child0 = scene->CreateChild("Child_0");
    auto child00 = child0->CreateChild("Child_0_0");
    auto child000 = child00->CreateChild("Child_0_0_0");
    auto child01 = child0->CreateChild("Child_0_1");
    auto child1 = scene->CreateChild("Child_1");
    auto child2 = scene->CreateChild("Child_2");
    auto child20 = child2->CreateChild("Child_2_0");

    child20->CreateComponent<StaticModel>();

    CHECK(scene->GetChild("Child_0", true) == child0);
    CHECK(scene->GetChild("Child_2_0", true) == child20);

    CHECK(scene->FindChild("Child_0/Child_0_0/Child_0_0_0") == child000);
    CHECK(scene->FindChild("#0/#0/#0") == child000);
    CHECK(scene->FindChild("Child_0/Child_0_1") == child01);
    CHECK(scene->FindChild("#0/#1") == child01);
    CHECK(scene->FindChild("Child_2") == child2);
    CHECK(scene->FindChild("#2") == child2);
    CHECK(scene->FindChild("Child_2/Child_2_0") == child20);
    CHECK(scene->FindChild("#2/#0") == child20);

    CHECK(Tests::GetAttributeValue(child20->FindComponentAttribute("@/Name")) == Variant(child20->GetName()));
    CHECK(Tests::GetAttributeValue(child20->FindComponentAttribute("@StaticModel/LOD Bias")) == Variant(1.0f));
}

TEST_CASE("Scene LoadXML from SceneResource")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    MemoryBuffer xml{R"(<resource _id="1">
	<nodes>
		<node _id="3">
		</node>
	</nodes>
</resource>)"};

    auto scene = MakeShared<Scene>(context);
    REQUIRE(scene->LoadXML(xml));

    REQUIRE(1 == scene->GetNumChildren());
}

TEST_CASE("Scene LoadXML from old XML")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    MemoryBuffer xml{R"(<scene>
		<node>
		</node>
</scene>)"};

    auto scene = MakeShared<Scene>(context);
    REQUIRE(scene->LoadXML(xml));

    REQUIRE(1 == scene->GetNumChildren());
}

TEST_CASE("Scene LoadXML from incorrect XML returns false")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const ea::string data = GENERATE("<unknown/>", "<material><technique name=\"a\"/></material>",
        "<element><attribute name=\"Name\" value=\"a\"/></element>", "<resource><resource></resource></resource>");

    // A wrong file does not remove the content of the scene
    auto scene = MakeShared<Scene>(context);
    scene->CreateChild("Child");

    MemoryBuffer xml{data};
    CHECK_FALSE(scene->LoadXML(xml));
    CHECK(scene->GetChild("Child"));

    auto mountPoint = MakeShared<MountedExternalMemory>(context, "memory");
    mountPoint->LinkMemory("wrong.xml", data);
    CHECK_FALSE(scene->LoadAsyncXML(mountPoint->OpenFile(FileIdentifier{"memory", "wrong.xml"}, FILE_READ)));
    CHECK(scene->GetChild("Child"));

    XMLFile xmlFile(context);
    REQUIRE(xmlFile.FromString(data));
    CHECK_FALSE(scene->LoadXML(xmlFile.GetRoot()));
    CHECK(scene->GetChild("Child"));
}

TEST_CASE("Scene LoadXML accepts each root that can contain a scene")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);

    for (const char* data : {"<scene/>", "<node/>", "<level><node/></level>", "<resource/>",
             "<resource><components/></resource>", "<resource><attributes/></resource>"})
    {
        MemoryBuffer xml{ea::string_view{data}};
        CHECK(scene->LoadXML(xml));
    }

    // Node::SaveXML does not use the name of the element
    XMLFile file(context);
    XMLElement root = file.CreateRoot("level");
    REQUIRE(scene->SaveXML(root));
    CHECK(scene->LoadXML(root));
}

TEST_CASE("Attribute animation wrap mode is loaded from XML")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto element = MakeShared<UIElement>(context);
    auto animation = MakeShared<ValueAnimation>(context);
    animation->SetKeyFrame(0.0f, IntVector2::ZERO);
    animation->SetKeyFrame(1.0f, IntVector2::ONE);
    element->SetAttributeAnimation("Position", animation, WM_ONCE);

    XMLFile xml(context);
    auto root = xml.CreateRoot("element");
    REQUIRE(element->SaveXML(root));

    auto loadedElement = MakeShared<UIElement>(context);
    REQUIRE(loadedElement->LoadXML(root));
    CHECK(loadedElement->GetAttributeAnimationWrapMode("Position") == WM_ONCE);
}

TEST_CASE("Scene LoadJSON from SceneResource")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto resource = MakeShared<SceneResource>(context);
    resource->GetScene()->CreateChild("Child");

    const bool asPrefab = GENERATE(false, true);
    VectorBuffer buffer;
    REQUIRE(resource->Save(buffer, InternalResourceFormat::Json, asPrefab));
    buffer.Seek(0);

    auto scene = MakeShared<Scene>(context);
    REQUIRE(scene->Load(buffer));
    CHECK(scene->GetChild("Child"));
}

TEST_CASE("Scene async load from SceneResource")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto resource = MakeShared<SceneResource>(context);
    resource->GetScene()->CreateChild("Child");

    const auto format = GENERATE(InternalResourceFormat::Xml, InternalResourceFormat::Json);
    const ea::string fileName = context->GetSubsystem<FileSystem>()->GetTemporaryDir() + "rbfx_test_async.scene";
    {
        auto file = MakeShared<File>(context, fileName, FILE_WRITE);
        REQUIRE(resource->Save(*file, format));
    }

    auto scene = MakeShared<Scene>(context);
    auto file = MakeShared<File>(context, fileName);
    if (format == InternalResourceFormat::Xml)
        REQUIRE(scene->LoadAsyncXML(file));
    else
        REQUIRE(scene->LoadAsyncJSON(file));
    scene->Update(0.1f);

    CHECK_FALSE(scene->IsAsyncLoading());
    CHECK(scene->GetChild("Child"));
}

namespace
{

class FailingComponent : public Component
{
    URHO3D_OBJECT(FailingComponent, Component);

public:
    using Component::Component;
    static void RegisterObject(Context* context) { context->AddFactoryReflection<FailingComponent>(); }

    bool LoadXML(const XMLElement& source) override { return false; }
    bool LoadJSON(const JSONValue& source) override { return false; }
};

} // namespace

TEST_CASE("Failed async scene load does not stay in the loading state")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto guard = Tests::MakeScopedReflection<Tests::RegisterObject<FailingComponent>>(context);

    const bool isJson = GENERATE(false, true);
    const ea::string fileName = context->GetSubsystem<FileSystem>()->GetTemporaryDir() + "rbfx_test_failed.scene";
    {
        File file(context, fileName, FILE_WRITE);
        const ea::string data = isJson ? R"({"components": [{"type": "FailingComponent"}]})"
                                       : R"(<scene><component type="FailingComponent"/></scene>)";
        REQUIRE(file.Write(data.data(), data.size()) == data.size());
    }

    auto scene = MakeShared<Scene>(context);
    auto file = MakeShared<File>(context, fileName);
    if (isJson)
        CHECK_FALSE(scene->LoadAsyncJSON(file));
    else
        CHECK_FALSE(scene->LoadAsyncXML(file));
    CHECK_FALSE(scene->IsAsyncLoading());
}

TEST_CASE("Scene LoadXML returns false for invalid legacy XML")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto guard = Tests::MakeScopedReflection<Tests::RegisterObject<FailingComponent>>(context);
    MemoryBuffer xml{R"(<scene><component type="FailingComponent"/></scene>)"};

    auto scene = MakeShared<Scene>(context);
    CHECK_FALSE(scene->LoadXML(xml));
}

TEST_CASE("Scene Clear resets the scene attributes")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);

    scene->SetVar("Key", 1);
    scene->SetWorldOrigin({1, 2, 3});
    scene->AddLightmap("Textures/Lightmap.png");
    scene->SetTimeScale(2.0f);
    const Variant defaultWrap = scene->GetAttribute("Elapsed Time Wrap");
    scene->SetAttribute("Elapsed Time Wrap", DoubleVector3{10.0, 20.0, 30.0});
    scene->SetElapsedTime(5.0);
    scene->Clear();

    CHECK(scene->GetVars().empty());
    CHECK(scene->GetWorldOrigin() == IntVector3::ZERO);
    CHECK(scene->GetNumLightmaps() == 0);
    CHECK(scene->GetTimeScale() == 1.0f);
    CHECK(scene->GetElapsedTime() == 0.0f);
    CHECK(scene->GetAttribute("Elapsed Time Wrap") == defaultWrap);
}

TEST_CASE("Invalid enum value is saved as a number")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto path = scene->CreateChild()->CreateComponent<SplinePath>();
    path->SetAttribute("Interpolation Mode", 100);

    XMLFile xml(context);
    auto root = xml.CreateRoot("component");
    REQUIRE(path->SaveXML(root));
    CHECK(root.GetChild("attribute").GetInt("value") == 100);

    JSONValue json;
    REQUIRE(path->SaveJSON(json));
    CHECK(json.Get("attributes").Get("Interpolation Mode").GetInt() == 100);

    auto loadedXml = MakeShared<SplinePath>(context);
    REQUIRE(loadedXml->LoadXML(root));
    CHECK(loadedXml->GetAttribute("Interpolation Mode").GetInt() == 100);

    auto loadedJson = MakeShared<SplinePath>(context);
    REQUIRE(loadedJson->LoadJSON(json));
    CHECK(loadedJson->GetAttribute("Interpolation Mode").GetInt() == 100);

    const NodePrefab prefab = path->GetNode()->GeneratePrefab();
    CHECK(prefab.GetComponents().size() == 1);
}

TEST_CASE("SplinePath limits the control point count")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto path = MakeShared<SplinePath>(context);

    path->SetControlPointIdsAttr({Variant{2000000000u}});
    CHECK(path->GetControlPointIdsAttr().size() == 1025);
}

TEST_CASE("SplinePath saves the controlled node")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto path = scene->CreateChild()->CreateComponent<SplinePath>();
    Node* controlled = scene->CreateChild("Controlled");

    path->SetControlledNode(controlled);
    CHECK(path->GetControlledIdAttr() == controlled->GetID());
}

TEST_CASE("SplinePath moves the knot of the moved point when a point is disabled")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto path = scene->CreateChild()->CreateComponent<SplinePath>();
    path->SetInterpolationMode(LINEAR_CURVE);

    Node* first = scene->CreateChild();
    Node* second = scene->CreateChild();
    Node* third = scene->CreateChild();
    path->AddControlPoint(first, 0);
    path->AddControlPoint(second, 1);
    path->AddControlPoint(third, 2);

    second->SetEnabled(false);
    third->SetPosition({10.0f, 0.0f, 0.0f});

    CHECK(path->GetPoint(1.0f).Equals({10.0f, 0.0f, 0.0f}));
    CHECK(path->GetPoint(0.5f).Equals({5.0f, 0.0f, 0.0f}));
}

TEST_CASE("Unknown component keeps its data on save")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const auto format = GENERATE(InternalResourceFormat::Xml, InternalResourceFormat::Json);
    const bool legacy = GENERATE(false, true);

    auto source = MakeShared<SceneResource>(context);
    source->GetScene()->CreateChild("Child")->CreateComponent<StaticModel>()->SetOcclusionLodLevel(3);

    VectorBuffer buffer;
    if (!legacy)
        REQUIRE(source->Save(buffer, format));
    else if (format == InternalResourceFormat::Xml)
        REQUIRE(source->GetScene()->SaveXML(buffer));
    else
        REQUIRE(source->GetScene()->SaveJSON(buffer));

    ea::string text(reinterpret_cast<const char*>(buffer.GetData()), buffer.GetSize());
    text.replace("\"StaticModel\"", "\"MissingComponent\"");

    auto scene = MakeShared<Scene>(context);
    MemoryBuffer input{text.data(), static_cast<unsigned>(text.size())};
    REQUIRE(scene->Load(input));
    scene->GetChild("Child")->Clone();

    // Delete and undo, as the editor does. Legacy data is not a part of the packed component.
    if (!legacy)
    {
        Component* component = scene->GetChild("Child")->GetComponents()[0];
        const PackedComponentData packedComponent{component};
        component->Remove();
        Component* restored = packedComponent.SpawnExact(scene);
        REQUIRE(restored);

        SerializablePrefab restoredPrefab;
        restoredPrefab.Import(restored);
        CHECK(restoredPrefab.GetTypeNameHash() == StringHash{"MissingComponent"});
        CHECK_FALSE(restoredPrefab.GetAttributes().empty());
    }

    VectorBuffer output;
    if (!legacy)
    {
        auto resource = MakeShared<SceneResource>(context);
        MemoryBuffer resourceInput{text.data(), static_cast<unsigned>(text.size())};
        REQUIRE(resource->Load(resourceInput));
        REQUIRE(resource->Save(output, format));
    }
    else if (format == InternalResourceFormat::Xml)
        REQUIRE(scene->SaveXML(output));
    else
        REQUIRE(scene->SaveJSON(output));

    const ea::string saved(reinterpret_cast<const char*>(output.GetData()), output.GetSize());
    CHECK(saved.contains("MissingComponent"));
    CHECK(saved.contains("Occlusion LOD Level"));
}

namespace
{

struct AnimatedElement : public UIElement
{
    using UIElement::UIElement;
    using UIElement::UpdateAttributeAnimations;
};

}

TEST_CASE("Animation event handler may change attribute animations")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto element = MakeShared<AnimatedElement>(context);
    auto animation = MakeShared<ValueAnimation>(context);
    animation->SetKeyFrame(0.0f, IntVector2::ZERO);
    animation->SetKeyFrame(1.0f, IntVector2::ONE);
    animation->SetEventFrame(0.5f, "TestAnimationEvent");
    element->SetAttributeAnimation("Position", animation);

    unsigned numEvents = 0;
    element->SubscribeToEvent(element, "TestAnimationEvent",
        [&]
    {
        ++numEvents;
        element->SetAttributeAnimation("Position", nullptr);
        element->SetAttributeAnimation("Min Size", animation);
        element->SetAttributeAnimation("Max Size", animation);
    });
    element->UpdateAttributeAnimations(0.6f);

    CHECK(numEvents == 1);
    CHECK_FALSE(element->GetAttributeAnimation("Position"));
    CHECK(element->GetAttributeAnimation("Min Size"));

    // The handler destroys the animated object between two events
    element->RemoveAttributeAnimation("Min Size");
    element->RemoveAttributeAnimation("Max Size");
    animation->SetEventFrame(0.5f, "TestAnimationEvent");
    element->SetAttributeAnimation("Position", animation);

    auto receiver = MakeShared<UIElement>(context);
    receiver->SubscribeToEvent(element.Get(), "TestAnimationEvent", [&] { element = nullptr; });
    element->UnsubscribeFromEvent("TestAnimationEvent");
    // Keep the raw pointer: the update destroys the only owner
    AnimatedElement* rawElement = element;
    rawElement->UpdateAttributeAnimations(0.6f);
    CHECK_FALSE(element);
}

TEST_CASE("Animation event frames are sent once")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const WrapMode wrapMode = GENERATE(WM_ONCE, WM_CLAMP, WM_LOOP);

    auto element = MakeShared<AnimatedElement>(context);
    auto animation = MakeShared<ValueAnimation>(context);
    animation->SetKeyFrame(0.0f, IntVector2::ZERO);
    animation->SetKeyFrame(1.0f, IntVector2::ONE);
    animation->SetEventFrame(0.0f, "TestAnimationEvent");
    animation->SetEventFrame(0.5f, "TestAnimationEvent");
    element->SetAttributeAnimation("Position", animation, wrapMode);

    unsigned numEvents = 0;
    element->SubscribeToEvent(element, "TestAnimationEvent", [&] { ++numEvents; });
    element->UpdateAttributeAnimations(0.0f);
    CHECK(numEvents == 1);
    element->UpdateAttributeAnimations(0.5f);
    CHECK(numEvents == 2);
    element->UpdateAttributeAnimations(0.0f);
    CHECK(numEvents == 2);

    // Rewind to the first event
    element->SetAttributeAnimationTime("Position", 0.0f);
    CHECK(numEvents == 3);
}

TEST_CASE("Double animation is interpolated")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const InterpMethod method = GENERATE(IM_LINEAR, IM_SPLINE);

    auto animation = MakeShared<ValueAnimation>(context);
    animation->SetInterpolationMethod(method);
    animation->SetKeyFrame(0.0f, 0.0);
    animation->SetKeyFrame(1.0f, 2.0);
    animation->SetKeyFrame(2.0f, 4.0);

    const double value = animation->GetAnimationValue(0.5f).GetDouble();
    CHECK(value > 0.0);
    CHECK(value < 2.0);
}

TEST_CASE("Event-only animation has no value")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto element = MakeShared<AnimatedElement>(context);
    element->SetPosition(IntVector2{3, 4});

    auto animation = MakeShared<ValueAnimation>(context);
    animation->SetValueType(VAR_INTVECTOR2);
    animation->SetInterpolationMethod(IM_NONE);
    animation->SetEventFrame(0.0f, "TestAnimationEvent");
    animation->SetEventFrame(1.0f, "TestAnimationEvent");
    CHECK_FALSE(animation->IsValid());
    element->SetAttributeAnimation("Position", animation);

    unsigned numEvents = 0;
    element->SubscribeToEvent(element, "TestAnimationEvent", [&] { ++numEvents; });
    element->UpdateAttributeAnimations(0.5f);

    CHECK(numEvents == 1);
    CHECK(element->GetPosition() == IntVector2{3, 4});
}

TEST_CASE("ObjectAnimation reload removes old animations from targets")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto element = MakeShared<UIElement>(context);
    auto animation = MakeShared<ObjectAnimation>(context);
    auto valueAnimation = MakeShared<ValueAnimation>(context);
    valueAnimation->SetKeyFrame(0.0f, 0.0f);
    valueAnimation->SetKeyFrame(1.0f, 1.0f);
    animation->AddAttributeAnimation("Opacity", valueAnimation);
    element->SetObjectAnimation(animation);
    REQUIRE(element->GetAttributeAnimation("Opacity"));

    REQUIRE(animation->LoadJSON(JSONValue{}));
    CHECK(!element->GetAttributeAnimation("Opacity"));
}

namespace
{

class FixedOnlyComponent : public LogicComponent
{
    URHO3D_OBJECT(FixedOnlyComponent, LogicComponent);

public:
    explicit FixedOnlyComponent(Context* context)
        : LogicComponent(context)
    {
        SetUpdateEventMask(USE_FIXEDUPDATE);
    }

    void Update(float timeStep) override { ++numUpdates_; }

    unsigned numUpdates_{};
};

} // namespace

TEST_CASE("LogicComponent does not update against its mask after a fixed update")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto component = MakeShared<FixedOnlyComponent>(context);
    scene->CreateChild()->AddComponent(component, 0);

    VariantMap eventData;
    scene->SendEvent(E_PHYSICSPRESTEP, eventData);
    scene->SendEvent(E_SCENEUPDATE, eventData);
    CHECK(component->numUpdates_ == 0);
}

TEST_CASE("Scene reports no nodes for a removed tag")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* node = scene->CreateChild();
    node->AddTag("Tag");
    node->RemoveTag("Tag");

    ea::vector<Node*> nodes;
    CHECK_FALSE(scene->GetNodesWithTag(nodes, "Tag"));
}

TEST_CASE("Save does not apply attributes")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto path = scene->CreateChild()->CreateComponent<SplinePath>();
    path->SetAttribute("Controlled", scene->CreateChild()->GetID());

    JSONFile json(context);
    REQUIRE(json.SaveObject("component", *path));
    CHECK(path->GetControlledNode() == nullptr);
}

TEST_CASE("SplinePath clears the controlled node by attribute")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto path = scene->CreateChild()->CreateComponent<SplinePath>();
    path->SetControlledNode(scene->CreateChild());

    path->SetAttribute("Controlled", 0u);
    path->ApplyAttributes();
    CHECK(path->GetControlledNode() == nullptr);
}

TEST_CASE("SplinePath updates the length after a point moves")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto path = scene->CreateChild()->CreateComponent<SplinePath>();
    path->SetInterpolationMode(LINEAR_CURVE);
    path->AddControlPoint(scene->CreateChild(), 0);
    Node* second = scene->CreateChild();
    path->AddControlPoint(second, 1);

    second->SetPosition({10.0f, 0.0f, 0.0f});
    CHECK(path->GetLength() == Catch::Approx(10.0f));
    second->SetPosition({20.0f, 0.0f, 0.0f});
    CHECK(path->GetLength() == Catch::Approx(20.0f));
}

TEST_CASE("SplinePath continues from the set position")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    auto path = scene->CreateChild()->CreateComponent<SplinePath>();
    path->SetInterpolationMode(LINEAR_CURVE);
    path->AddControlPoint(scene->CreateChild(), 0);
    Node* second = scene->CreateChild();
    second->SetPosition({10.0f, 0.0f, 0.0f});
    path->AddControlPoint(second, 1);
    Node* controlled = scene->CreateChild();
    path->SetControlledNode(controlled);

    path->SetPosition(0.5f);
    path->Move(1.0f);
    CHECK(controlled->GetWorldPosition().Equals({6.0f, 0.0f, 0.0f}, 0.01f));
}
