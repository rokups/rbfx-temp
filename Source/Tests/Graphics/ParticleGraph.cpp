// Copyright (c) 2021-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"
#include "../ModelUtils.h"
#include "Urho3D/IO/MemoryBuffer.h"
#include "Urho3D/Resource/XMLArchive.h"

#include <Urho3D/Particles/ParticleGraphLayer.h>
#include <Urho3D/Particles/ParticleGraphLayerInstance.h>
#include <Urho3D/Graphics/Material.h>
#include <Urho3D/Graphics/Model.h>
#include <Urho3D/Graphics/Octree.h>
#include <Urho3D/Graphics/OctreeQuery.h>
#include <Urho3D/Resource/ResourceCache.h>
#include <Urho3D/Particles/ParticleGraphEffect.h>
#include <Urho3D/Particles/All.h>
#include <Urho3D/Particles/Emitter.h>
#include <Urho3D/Particles/ParticleGraphSystem.h>
#include <Urho3D/Resource/Graph.h>
#include <Urho3D/Scene/Scene.h>
#include <EASTL/variant.h>
#ifdef URHO3D_PHYSICS
#include <Urho3D/Physics/CollisionShape.h>
#include <Urho3D/Physics/PhysicsWorld.h>
#include <Urho3D/Physics/RigidBody.h>
#endif

using namespace Urho3D;
using ParticleGraphNodes::EmitFrom;

namespace
{

/// Load an effect with one layer from the nodes of its graphs.
SharedPtr<ParticleGraphEffect> LoadEffect(Context* context, const ea::string& emitNodes, const ea::string& initNodes,
    const ea::string& updateNodes, const ea::string& layerAttributes = "")
{
    const ea::string xml = "<particleGraphEffect><layers><layer type=\"ParticleGraphLayer\" capacity=\"1000\" "
        + layerAttributes + "><emit><nodes>" + emitNodes + "</nodes></emit><init><nodes>" + initNodes
        + "</nodes></init><update><nodes>" + updateNodes + "</nodes></update></layer></layers></particleGraphEffect>";
    MemoryBuffer buffer(xml);
    auto effect = MakeShared<ParticleGraphEffect>(context);
    REQUIRE(effect->Load(buffer));
    return effect;
}

/// Create an emitter with the effect in a new child node of the scene.
ParticleGraphEmitter* CreateEmitter(Scene* scene, ParticleGraphEffect* effect)
{
    auto emitter = scene->CreateChild()->CreateComponent<ParticleGraphEmitter>();
    emitter->SetEffect(effect);
    return emitter;
}

/// Return the values of an attribute by name. The order of the attributes depends on the order of the loaded nodes.
template <class T> SparseSpan<T> GetValues(ParticleGraphLayerInstance* layer, const ea::string& name)
{
    const auto& layout = layer->GetLayer()->GetAttributeLayout();
    unsigned index = 0;
    while (index < layout.GetNumAttributes() && layout.GetName(index) != name)
        ++index;
    REQUIRE(index < layout.GetNumAttributes());
    return layer->GetAttributeValues<T>(index);
}

/// XML of a node that declares a particle attribute.
ea::string GetAttributeNode(unsigned id, const ea::string& name, const ea::string& type)
{
    return Format(R"(<node id="{}" name="GetAttribute"><out><pin name="{}" type="{}" /></out></node>)", id, name, type);
}

/// Emit particles from a shape node with the properties. Return the positions of the particles.
ea::vector<Vector3> EmitFromShape(Context* context, const ea::string& shape, const ea::string& properties)
{
    const auto effect = LoadEffect(context, "",
        Format(R"(<node id="1" name="{}"><properties>{}</properties>
            <out><pin name="position" type="Vector3" /><pin name="velocity" type="Vector3" /></out></node>
            <node id="2" name="SetAttribute"><in><pin name="" type="Vector3" node="1" pin="position" /></in>
            <out><pin name="pos" type="Vector3" /></out></node>)", shape, properties), "");
    const auto scene = MakeShared<Scene>(context);
    auto layer = CreateEmitter(scene, effect)->GetLayer(0);
    layer->EmitNewParticles(1000);

    ea::vector<Vector3> result;
    for (unsigned i = 0; i < layer->GetNumActiveParticles(); ++i)
        result.push_back(layer->GetAttributeValues<Vector3>(0)[i]);
    REQUIRE(result.size() == 1000);
    return result;
}

/// Return all drawables in the octree of the scene.
ea::vector<Drawable*> GetDrawables(Scene* scene)
{
    ea::vector<Drawable*> result;
    AllContentOctreeQuery query(result, DRAWABLE_ANY, DEFAULT_VIEWMASK);
    scene->GetOrCreateComponent<Octree>()->GetDrawables(query);
    return result;
}

#ifdef URHO3D_PHYSICS
/// Load an effect that moves its particles with the Bounce node. The attributes are the position and the velocity.
SharedPtr<ParticleGraphEffect> LoadBounceEffect(Context* context)
{
    return LoadEffect(context, "", "", GetAttributeNode(1, "pos", "Vector3") + GetAttributeNode(2, "vel", "Vector3") + R"(
        <node id="3" name="Bounce"><properties><property name="BounceFactor" type="Float" value="1" /></properties>
            <in><pin name="position" type="Vector3" node="1" pin="pos" /><pin name="velocity" type="Vector3" node="2" pin="vel" /></in>
            <out><pin name="newPosition" type="Vector3" /><pin name="newVelocity" type="Vector3" /></out></node>
        <node id="4" name="SetAttribute"><in><pin name="" type="Vector3" node="3" pin="newPosition" /></in>
            <out><pin name="pos" type="Vector3" /></out></node>
        <node id="5" name="SetAttribute"><in><pin name="" type="Vector3" node="3" pin="newVelocity" /></in>
            <out><pin name="vel" type="Vector3" /></out></node>)");
}
#endif

/// Return the attribute that has the constant value after the init graph.
template <class T> T CopyConstantToAttribute(Context* context, const ea::string& type, const ea::string& value)
{
    const auto effect = LoadEffect(context, "",
        Format(R"(<node id="1" name="SetAttribute"><in><pin name="" type="{0}" value="{1}" /></in>
            <out><pin name="attr" type="{0}" /></out></node>)", type, value), "");
    const auto scene = MakeShared<Scene>(context);
    auto layer = CreateEmitter(scene, effect)->GetLayer(0);
    layer->EmitNewParticles(1);
    REQUIRE(layer->GetNumActiveParticles() == 1);
    return layer->GetAttributeValues<T>(0)[0];
}

/// Return the text of a node with all nodes that it uses.
ea::string DescribeNode(GraphNode* node)
{
    ea::string result = node->GetName() + "(";
    for (const GraphNodeProperty& property : node->GetProperties())
        result += property.GetName() + "=" + property.value_.ToString() + ",";
    for (unsigned i = 0; i < node->GetNumInputs(); ++i)
    {
        const auto input = node->GetInput(i);
        const auto source = node->GetGraph()->GetConnectedPin(*input.GetPin());
        result += input.GetPin()->GetName() + "="
            + (source ? DescribeNode(source.GetNode()) + "." + source.GetPin()->GetName() : input.GetPin()->GetValue().ToString()) + ",";
    }
    for (unsigned i = 0; i < node->GetNumOutputs(); ++i)
        result += "->" + node->GetOutput(i).GetPin()->GetName();
    return result + ")";
}

/// Return the sorted text of all nodes. The order and the IDs of the nodes can change when a graph is saved.
ea::vector<ea::string> DescribeGraph(Graph& graph)
{
    ea::vector<unsigned> ids;
    graph.GetNodeIds(ids);
    ea::vector<ea::string> result;
    for (const unsigned id : ids)
        result.push_back(DescribeNode(graph.GetNode(id)));
    ea::sort(result.begin(), result.end());
    return result;
}

} // namespace

TEST_CASE("Test particle graph serialization")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto graph = MakeShared<Graph>(context);

    auto const1 = graph->Create("Constant")->WithProperty("Value", 1.0f)->WithOutput("out");
    auto add = graph->Create("Add")->
        WithInput("x", 0.5f)->
        WithInput("y", const1->GetOutput("out"))->WithOutput("out");
    auto setAttr = graph->Create("SetAttribute")->WithInput("", add->GetOutput("out"), VAR_FLOAT)->WithOutput("attr", VAR_FLOAT);
    auto getAttr = graph->Create("GetAttribute")->WithOutput("attr1", VAR_FLOAT);

    const auto particleGraph = MakeShared<ParticleGraph>(context);
    REQUIRE(particleGraph->LoadGraph(*graph));
    CHECK(particleGraph->GetNumNodes() == 5); // The value 0.5 becomes a Constant.
    const auto outGraph = MakeShared<Graph>(context);
    REQUIRE(particleGraph->SaveGraph(*outGraph));

    const auto restoredGraph = MakeShared<ParticleGraph>(context);
    REQUIRE(restoredGraph->LoadGraph(*outGraph));
    const auto restoredOutGraph = MakeShared<Graph>(context);
    REQUIRE(restoredGraph->SaveGraph(*restoredOutGraph));

    CHECK(DescribeGraph(*restoredOutGraph) == DescribeGraph(*outGraph));
}

TEST_CASE("Test simple particle graph")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto resourceCache = context->GetSubsystem<ResourceCache>();
    auto material = MakeShared<Material>(context);
    material->SetName("Materials/DefaultGrey.xml");
    resourceCache->AddManualResource(material);

    const auto effect = MakeShared<ParticleGraphEffect>(context);
    effect->SetNumLayers(1);
    auto layer = effect->GetLayer(0);
    {
        auto& initGraph = layer->GetInitGraph();

        auto c = MakeShared<ParticleGraphNodes::Constant>(context);
        c->SetValue(Vector3(1,2,3));
        auto constIndex = initGraph.Add(c);

        auto set = MakeShared<ParticleGraphNodes::SetAttribute>(context);
        set->SetAttributeName("pos");
        set->SetAttributeType(VAR_VECTOR3);
        set->SetPinSource(set->GetPinIndex(""), constIndex);
        auto setIndex = initGraph.Add(set);
    }
    {
        auto& updateGraph = layer->GetUpdateGraph();
        auto get = MakeShared<ParticleGraphNodes::GetAttribute>(context);
        get->SetAttributeName("pos");
        get->SetAttributeType(VAR_VECTOR3);
        auto getIndex = updateGraph.Add(get);

        auto c = MakeShared<ParticleGraphNodes::Constant>(context);
        c->SetValue(Vector2(1, 2));
        auto constIndex = updateGraph.Add(c);

        auto frame = MakeShared<ParticleGraphNodes::Constant>(context);
        frame->SetValue(0.0f);
        auto frameIndex = updateGraph.Add(frame);

        auto rotation = MakeShared<ParticleGraphNodes::Constant>(context);
        rotation->SetValue(0.0f);
        auto rotationIndex = updateGraph.Add(rotation);
        

        auto color = MakeShared<ParticleGraphNodes::Constant>(context);
        color->SetValue(Color(1.0f, 1.0f, 1.0f, 1.0f));
        auto colorIndex = updateGraph.Add(color);

        auto log = MakeShared<ParticleGraphNodes::Print>(context);
        log->SetPinSource(0, getIndex);
        auto logIndex = updateGraph.Add(log);

        auto ct = MakeShared<ParticleGraphNodes::Constant>(context);
        ct->SetValue(0.0f);
        auto constTIndex = updateGraph.Add(ct);

        auto curve = MakeShared<ParticleGraphNodes::Curve>(context);
        VariantCurve variantCurve;
        variantCurve.AddKeyFrame(VariantCurvePoint{0.0f, Vector3(0,1,2)});
        curve->SetCurve(variantCurve);
        curve->SetPinSource(0, constTIndex);
        auto curveIndex = updateGraph.Add(curve);

        auto direction = MakeShared<ParticleGraphNodes::Constant>(context);
        direction->SetValue(Vector3::UP);
        auto directionIndex = updateGraph.Add(direction);

        auto render = MakeShared<ParticleGraphNodes::RenderBillboard>(context);
        render->SetMaterial(ResourceRef(Material::GetTypeNameStatic(), "Materials/DefaultGrey.xml"));
        render->SetPinSource(0, curveIndex, 1);
        render->SetPinSource(1, constIndex);
        render->SetPinSource(2, frameIndex);
        render->SetPinSource(3, colorIndex);
        render->SetPinSource(4, rotationIndex);
        render->SetPinSource(5, directionIndex);
        auto renderIndex = updateGraph.Add(render);

    }

    VectorBuffer buf;
    effect->Save(buf);
    ea::string xml((char*)buf.GetData(), (char*)buf.GetData() + buf.GetPosition());


    const auto scene = MakeShared<Scene>(context);
    const auto node = scene->CreateChild();
    auto emitter = node->CreateComponent<ParticleGraphEmitter>();
    emitter->SetEffect(effect);
    CHECK(emitter->EmitNewParticle(0));

    Tests::RunFrame(context, 0.1f, 0.1f);

    auto layerInstance = emitter->GetLayer(0);
    REQUIRE(layerInstance->GetNumActiveParticles() == 1);
    CHECK(GetValues<Vector3>(layerInstance, "pos")[0].Equals({1.0f, 2.0f, 3.0f}));

    // The billboard is at the position from the curve.
    const auto drawables = GetDrawables(scene);
    REQUIRE(drawables.size() == 1);
    CHECK(drawables[0]->GetWorldBoundingBox().Center().Equals({0.0f, 1.0f, 2.0f}));
}

TEST_CASE("Test const")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto effect = MakeShared<ParticleGraphEffect>(context);
    auto xml = R"(<particleGraphEffect>
    <layers>
	    <layer capacity="10">
		    <emit>
			    <nodes>
			    </nodes>
		    </emit>
		    <init>
			    <nodes>
				    <node id="1" name="Constant">
					    <properties>
						    <property name="Value" type="Vector3" value="1 2 3" />
					    </properties>
					    <out>
						    <pin type="Vector3" name="out" />
					    </out>
				    </node>
				    <node id="2" name="SetAttribute">
					    <in>
						    <pin type="Vector3" name="" node="1" pin="out" />
					    </in>
					    <out>
						    <pin type="Vector3" name="pos" />
					    </out>
				    </node>
			    </nodes>
		    </init>
		    <update>
			    <nodes>
			    </nodes>
		    </update>
	    </layer>
    </layers>
</particleGraphEffect>)";
    MemoryBuffer buffer(xml);
    REQUIRE(effect->Load(buffer));
    REQUIRE(effect->GetLayer(0)->GetInitGraph().GetNumNodes() >= 2);

    const auto scene = MakeShared<Scene>(context);
    const auto node = scene->CreateChild();
    auto emitter = node->CreateComponent<ParticleGraphEmitter>();
    emitter->SetEffect(effect);
    REQUIRE(emitter->EmitNewParticle(0));

    Tests::RunFrame(context, 0.1f, 0.1f);

    REQUIRE(emitter->GetLayer(0)->GetNumAttributes() > 0);
    auto attributeSpan = emitter->GetLayer(0)->GetAttributeValues<Vector3>(0);
    CHECK(attributeSpan[0] == Vector3(1, 2, 3));
}

TEST_CASE("Test Emit")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto effect = MakeShared<ParticleGraphEffect>(context);
    auto xml = R"(<particleGraphEffect>
    <layers>
	    <layer type="ParticleGraphLayer" capacity="10">
		    <emit>
			    <nodes>
    			    <node id="1" name="Emit">
					    <in>
						    <pin name="count" type="float" value="1" />
					    </in>
				    </node>
			    </nodes>
		    </emit>
		    <init>
			    <nodes>
			    </nodes>
		    </init>
		    <update>
			    <nodes>
			    </nodes>
		    </update>
	    </layer>
    </layers>
</particleGraphEffect>)";
    MemoryBuffer buffer(xml);
    REQUIRE(effect->Load(buffer));

    const auto scene = MakeShared<Scene>(context);
    const auto node = scene->CreateChild();
    auto emitter = node->CreateComponent<ParticleGraphEmitter>();
    emitter->SetEffect(effect);

    Tests::RunFrame(context, 0.1f, 0.1f);

    CHECK(emitter->CheckActiveParticles());
}

TEST_CASE("Test Burst")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto effect = MakeShared<ParticleGraphEffect>(context);
    auto xml = R"(<particleGraphEffect>
    <layers>
	    <layer type="ParticleGraphLayer" capacity="10">
		    <emit>
			    <nodes>
    			    <node id="1" name="BurstTimer">
	    			    <properties>
    	    			    <property name="Delay" type="float" value="0.15" />
    	    			    <property name="Interval" type="float" value="1.0" />
                            <property name="Cycles" type="int" value="2" />
	    			    </properties>
					    <in>
						    <pin name="count" type="float" value="1" />
					    </in>
					    <out>
						    <pin name="out" type="float" />
					    </out>
				    </node>
    			    <node id="2" name="Emit">
					    <in>
						    <pin name="count" type="float" node="1" pin="out" />
					    </in>
				    </node>
			    </nodes>
		    </emit>
		    <init>
			    <nodes>
			    </nodes>
		    </init>
		    <update>
			    <nodes>
			    </nodes>
		    </update>
	    </layer>
    </layers>
</particleGraphEffect>)";
    MemoryBuffer buffer(xml);
    REQUIRE(effect->Load(buffer));

    const auto scene = MakeShared<Scene>(context);
    const auto node = scene->CreateChild();
    auto emitter = node->CreateComponent<ParticleGraphEmitter>();
    emitter->SetEffect(effect);

    Tests::RunFrame(context, 0.1f, 0.1f);
    CHECK(!emitter->CheckActiveParticles());

    Tests::RunFrame(context, 0.1f, 0.1f);
    CHECK(emitter->CheckActiveParticles());
}

TEST_CASE("Test Expire")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto effect = MakeShared<ParticleGraphEffect>(context);
    auto xml = R"(<particleGraphEffect>
    <layers>
	    <layer type="ParticleGraphLayer" capacity="10">
		    <emit>
			    <nodes>
			    </nodes>
		    </emit>
		    <init>
			    <nodes>
			    </nodes>
		    </init>
		    <update>
			    <nodes>
				    <node id="1" name="Expire">
					    <in>
						    <pin name="time" type="float" value="1" />
						    <pin name="lifetime" type="float" value="1" />
					    </in>
				    </node>
			    </nodes>
		    </update>
	    </layer>
    </layers>
</particleGraphEffect>)";
    MemoryBuffer buffer(xml);
    REQUIRE(effect->Load(buffer));

    const auto scene = MakeShared<Scene>(context);
    const auto node = scene->CreateChild();
    auto emitter = node->CreateComponent<ParticleGraphEmitter>();
    emitter->SetEffect(effect);
    REQUIRE(emitter->EmitNewParticle(0));
    REQUIRE(emitter->EmitNewParticle(0));
    REQUIRE(emitter->EmitNewParticle(0));
    CHECK(emitter->GetLayer(0)->GetNumActiveParticles());

    Tests::RunFrame(context, 0.1f, 0.1f);

    CHECK(!emitter->GetLayer(0)->GetNumActiveParticles());
}

TEST_CASE("Test Make")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto effect = MakeShared<ParticleGraphEffect>(context);
    auto xml = R"(<particleGraphEffect>
    <layers>
	    <layer type="ParticleGraphLayer" capacity="10">
		    <emit>
			    <nodes>
			    </nodes>
		    </emit>
		    <init>
			    <nodes>
				    <node id="1" name="Make">
					    <in>
						    <pin name="x" type="float" value="2" />
						    <pin name="y" type="float" value="3" />
					    </in>
					    <out>
						    <pin name="out" type="Vector2" />
					    </out>
				    </node>
				    <node id="2" name="SetAttribute">
					    <in>
						    <pin name="" type="Vector2" node="1" pin="out" />
					    </in>
					    <out>
						    <pin name="attr" type="Vector2" />
					    </out>
				    </node>
			    </nodes>
		    </init>
		    <update>
			    <nodes>
			    </nodes>
		    </update>
	    </layer>
    </layers>
</particleGraphEffect>)";
    MemoryBuffer buffer(xml);
    REQUIRE(effect->Load(buffer));

    const auto scene = MakeShared<Scene>(context);
    const auto node = scene->CreateChild();
    auto emitter = node->CreateComponent<ParticleGraphEmitter>();
    emitter->SetEffect(effect);
    REQUIRE(emitter->EmitNewParticle(0));
    REQUIRE(emitter->GetLayer(0)->GetNumAttributes() > 0);
    auto attributeSpan = emitter->GetLayer(0)->GetAttributeValues<Vector2>(0);
    CHECK(attributeSpan[0] == Vector2(2, 3));
}

TEST_CASE("Test Make IntVector2")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto effect = MakeShared<ParticleGraphEffect>(context);
    auto xml = R"(<particleGraphEffect>
    <layers>
	    <layer type="ParticleGraphLayer" capacity="10">
		    <emit>
			    <nodes>
			    </nodes>
		    </emit>
		    <init>
			    <nodes>
				    <node id="1" name="Make">
					    <in>
						    <pin name="x" type="int" value="2" />
						    <pin name="y" type="int" value="3" />
					    </in>
					    <out>
						    <pin name="out" type="IntVector2" />
					    </out>
				    </node>
				    <node id="2" name="SetAttribute">
					    <in>
						    <pin name="" type="IntVector2" node="1" pin="out" />
					    </in>
					    <out>
						    <pin name="attr" type="IntVector2" />
					    </out>
				    </node>
			    </nodes>
		    </init>
		    <update>
			    <nodes>
			    </nodes>
		    </update>
	    </layer>
    </layers>
</particleGraphEffect>)";
    MemoryBuffer buffer(xml);
    REQUIRE(effect->Load(buffer));

    const auto scene = MakeShared<Scene>(context);
    const auto node = scene->CreateChild();
    auto emitter = node->CreateComponent<ParticleGraphEmitter>();
    emitter->SetEffect(effect);
    REQUIRE(emitter->EmitNewParticle(0));

    REQUIRE(emitter->GetLayer(0)->GetNumAttributes() > 0);
    auto attributeSpan = emitter->GetLayer(0)->GetAttributeValues<IntVector2>(0);
    CHECK(attributeSpan[0] == IntVector2(2, 3));
}

TEST_CASE("Particle emitter ignores a layer with an invalid graph")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    // The input pin of Print is not connected.
    const auto effect = LoadEffect(context, "", "", R"(<node id="1" name="Print" />)");
    const auto scene = MakeShared<Scene>(context);
    auto emitter = CreateEmitter(scene, effect);

    emitter->EmitNewParticle(0);
    emitter->Tick(0.1f);
    emitter->Reset();
    CHECK(emitter->GetLayer(0)->GetNumActiveParticles() == 0);
    CHECK(emitter->GetLayer(0)->GetNumAttributes() == 0);
}

TEST_CASE("Particle layer changes while the emitter runs")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto effect = LoadEffect(context, "", "", GetAttributeNode(1, "value", "Float"));
    const auto scene = MakeShared<Scene>(context);
    auto emitter = CreateEmitter(scene, effect);
    auto otherEmitter = CreateEmitter(scene, effect);
    auto instance = emitter->GetLayer(0);
    auto layer = effect->GetLayer(0);

    instance->EmitNewParticles(3);
    otherEmitter->GetLayer(0)->EmitNewParticles(3);
    instance->GetAttributeValues<float>(0)[2] = 5.0f;

    layer->SetTimeScale(2.0f);
    layer->SetLoop(true);
    emitter->Tick(0.1f);
    REQUIRE(instance->GetNumActiveParticles() == 3);
    CHECK(instance->GetAttributeValues<float>(0)[2] == 5.0f);

    layer->SetCapacity(2);
    instance->GetAttributeValues<float>(0);
    CHECK(instance->GetNumActiveParticles() == 0);
    instance->EmitNewParticles(5);
    CHECK(instance->GetNumActiveParticles() == 2);
    otherEmitter->GetLayer(0)->EmitNewParticles(5);
    CHECK(otherEmitter->GetLayer(0)->GetNumActiveParticles() == 2);

    // A graph that becomes invalid stops the emitter.
    layer->GetUpdateGraph().Add(MakeShared<ParticleGraphNodes::Print>(context));
    layer->Invalidate();
    emitter->Tick(0.1f);
    CHECK(instance->GetNumActiveParticles() == 0);
    CHECK(instance->GetNumAttributes() == 0);
}

TEST_CASE("Expire and Destroy remove one particle one time")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto effect = LoadEffect(context, "", "",
        GetAttributeNode(1, "time", "Float") + GetAttributeNode(2, "kill", "Bool") + GetAttributeNode(3, "id", "Int")
            + R"(<node id="4" name="Expire"><in><pin name="time" type="Float" node="1" pin="time" />
                <pin name="lifetime" type="Float" value="1" /></in></node>
                <node id="5" name="Destroy"><in><pin name="condition" type="Bool" node="2" pin="kill" /></in></node>)");
    const auto scene = MakeShared<Scene>(context);
    auto emitter = CreateEmitter(scene, effect);
    auto layer = emitter->GetLayer(0);

    const auto setParticle = [&](unsigned index, float time, bool kill, int id)
    {
        GetValues<float>(layer, "time")[index] = time;
        GetValues<bool>(layer, "kill")[index] = kill;
        GetValues<int>(layer, "id")[index] = id;
    };

    // Expire and Destroy select particle 1. Only Expire selects particle 3.
    layer->EmitNewParticles(5);
    for (int i = 0; i < 5; ++i)
        setParticle(i, i == 1 || i == 3 ? 2.0f : 0.0f, i == 1, i);
    emitter->Tick(0.1f);
    REQUIRE(layer->GetNumActiveParticles() == 3);
    ea::vector<int> ids;
    for (unsigned i = 0; i < 3; ++i)
        ids.push_back(GetValues<int>(layer, "id")[i]);
    ea::sort(ids.begin(), ids.end());
    CHECK(ids == ea::vector<int>{0, 2, 4});

    emitter->RemoveAllParticles();
    layer->EmitNewParticles(1);
    setParticle(0, 2.0f, true, 0);
    emitter->Tick(0.1f);
    CHECK(layer->GetNumActiveParticles() == 0);

    // A mark does not stay after the removal of its particle.
    layer->EmitNewParticles(1);
    layer->MarkForDeletion(0);
    emitter->RemoveAllParticles();
    layer->EmitNewParticles(2);
    setParticle(0, 0.0f, false, 0);
    setParticle(1, 0.0f, false, 1);
    emitter->Tick(0.1f);
    CHECK(layer->GetNumActiveParticles() == 2);
}

TEST_CASE("LimitVelocity writes the velocity of each particle")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    // Dampen above 1 is the same as 1.
    const auto [dampen, expectedSpeed] = GENERATE(ea::make_pair(0.5f, 6.0f), ea::make_pair(1.5f, 2.0f));
    const auto effect = LoadEffect(context, "", "", GetAttributeNode(1, "vel", "Vector3") + Format(R"(
        <node id="2" name="LimitVelocity"><properties><property name="Dampen" type="Float" value="{}" /></properties>
            <in><pin name="velocity" type="Vector3" node="1" pin="vel" /><pin name="limit" type="Float" value="2" /></in>
            <out><pin name="out" type="Vector3" /></out></node>
        <node id="3" name="SetAttribute"><in><pin name="" type="Vector3" node="2" pin="out" /></in>
            <out><pin name="out" type="Vector3" /></out></node>)", dampen));
    const auto scene = MakeShared<Scene>(context);
    auto emitter = CreateEmitter(scene, effect);
    auto layer = emitter->GetLayer(0);

    layer->EmitNewParticles(2);
    GetValues<Vector3>(layer, "vel")[0] = {1.0f, 0.0f, 0.0f};
    GetValues<Vector3>(layer, "vel")[1] = {10.0f, 0.0f, 0.0f};
    emitter->Tick(0.05f);
    const auto result = GetValues<Vector3>(layer, "out");
    CHECK(result[0].Equals({1.0f, 0.0f, 0.0f}));
    CHECK(result[1].Equals({expectedSpeed, 0.0f, 0.0f}));
}

TEST_CASE("Sphere and Hemisphere volumes use the radius and the thickness")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const ea::string shape = GENERATE("Sphere", "Hemisphere");
    const float thickness = GENERATE(0.0f, 0.5f, 1.0f);
    const auto positions = EmitFromShape(context, shape,
        Format(R"(<property name="Radius" type="Float" value="4" /><property name="Radius Thickness" type="Float" value="{}" />
            <property name="Scale" type="Vector3" value="1 1 1" /><property name="From" type="Int" value="1" />)", thickness));

    float minDistance = M_INFINITY;
    float maxDistance = 0.0f;
    for (const Vector3& position : positions)
    {
        minDistance = Min(minDistance, position.Length());
        maxDistance = Max(maxDistance, position.Length());
    }
    const float inner = 4.0f * (1.0f - thickness);
    CHECK(minDistance > inner - 0.001f);
    CHECK(minDistance < inner + 1.5f);
    CHECK(maxDistance > 3.9f);
    CHECK(maxDistance < 4.001f);
}

TEST_CASE("Expire and Destroy in the init graph remove the new particle")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const ea::string node = GENERATE(
        R"(<node id="3" name="Expire"><in><pin name="time" type="Float" value="1" />
            <pin name="lifetime" type="Float" node="1" pin="life" /></in></node>)",
        R"(<node id="3" name="Destroy"><in><pin name="condition" type="Bool" node="2" pin="kill" /></in></node>)");
    const auto effect = LoadEffect(context, "",
        GetAttributeNode(1, "life", "Float") + GetAttributeNode(2, "kill", "Bool") + GetAttributeNode(4, "id", "Int") + node, "");
    const auto scene = MakeShared<Scene>(context);
    auto emitter = CreateEmitter(scene, effect);
    auto layer = emitter->GetLayer(0);

    // The attribute memory keeps its values after the removal of the particles.
    layer->EmitNewParticles(3);
    for (int i = 0; i < 3; ++i)
    {
        GetValues<float>(layer, "life")[i] = i == 2 ? 0.5f : 5.0f;
        GetValues<bool>(layer, "kill")[i] = i == 2;
        GetValues<int>(layer, "id")[i] = i;
    }
    emitter->RemoveAllParticles();

    layer->EmitNewParticles(2);
    layer->EmitNewParticles(1);
    emitter->Tick(0.1f);
    REQUIRE(layer->GetNumActiveParticles() == 2);
    CHECK(GetValues<int>(layer, "id")[0] == 0);
    CHECK(GetValues<int>(layer, "id")[1] == 1);
}

TEST_CASE("Box uses the thickness for the surface and the edges")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto getMinDistanceToCenter = [&](EmitFrom from, float thickness)
    {
        const auto positions = EmitFromShape(context, "Box",
            Format(R"(<property name="Box Thickness" type="Vector3" value="{0} {0} {0}" />
                <property name="Scale" type="Vector3" value="1 1 1" /><property name="From" type="Int" value="{1}" />)",
                thickness, static_cast<int>(from)));
        float result = M_INFINITY;
        for (const Vector3& position : positions)
        {
            const Vector3 distance = position.Abs();
            CHECK(Max(distance.x_, Max(distance.y_, distance.z_)) <= 1.0f);
            // The second largest coordinate is at the surface for an edge.
            const float largest = Max(distance.x_, Max(distance.y_, distance.z_));
            const float smallest = Min(distance.x_, Min(distance.y_, distance.z_));
            const float middle = distance.x_ + distance.y_ + distance.z_ - largest - smallest;
            result = Min(result, from == EmitFrom::Edge ? middle : largest);
        }
        return result;
    };

    for (const EmitFrom from : {EmitFrom::Surface, EmitFrom::Edge})
    {
        CHECK(getMinDistanceToCenter(from, 0.0f) > 0.999f);
        const float distance = getMinDistanceToCenter(from, 0.25f);
        CHECK(distance > 0.749f);
        CHECK(distance < 0.8f);
    }
}

TEST_CASE("Particle shape nodes have the scale of one by default")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const ea::string shape = GENERATE("Box", "Circle", "Cone", "Sphere", "Hemisphere");
    const auto positions = EmitFromShape(context, shape, shape == "Box" ? R"(<property name="From" type="Int" value="2" />)"
        : shape == "Circle" ? R"(<property name="Radius" type="Float" value="1" />)"
        : R"(<property name="Radius" type="Float" value="1" /><property name="From" type="Int" value="2" />)");
    for (const Vector3& position : positions)
        REQUIRE(position.Length() > 0.999f);
}

TEST_CASE("EmitterScale returns the scale of the emitter node")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto effect = MakeShared<ParticleGraphEffect>(context);
    effect->SetNumLayers(1);
    auto& graph = effect->GetLayer(0)->GetInitGraph();
    const unsigned scaleIndex = graph.Add(MakeShared<ParticleGraphNodes::EmitterScale>(context));
    auto set = MakeShared<ParticleGraphNodes::SetAttribute>(context);
    set->SetAttributeType(VAR_VECTOR3);
    set->SetPinSource(set->GetPinIndex(""), scaleIndex);
    graph.Add(set);

    const auto scene = MakeShared<Scene>(context);
    auto emitter = CreateEmitter(scene, effect);
    emitter->GetNode()->SetPosition({10.0f, 0.0f, 0.0f});
    emitter->GetNode()->SetScale({1.0f, 2.0f, 3.0f});
    emitter->EmitNewParticle(0);
    CHECK(emitter->GetLayer(0)->GetAttributeValues<Vector3>(0)[0].Equals({1.0f, 2.0f, 3.0f}));
}

TEST_CASE("Particle nodes are registered, saved and loaded")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const ea::string name =
        GENERATE("Clamp", "EmitterPosition", "EmitterRotation", "EmitterScale", "LocalToWorld", "WorldToLocal");
    CHECK(context->GetSubsystem<ParticleGraphSystem>()->CreateObject(StringHash(name)));

    const auto effect = LoadEffect(context, "",
        Format(R"(<node id="1" name="{}">{}<out><pin name="out" /></out></node><node id="2" name="Print"><in>
            <pin name="value" node="1" pin="out" /></in></node>)", name,
            name == "Clamp" ? R"(<in><pin name="x" type="Vector2" value="2 0.5" /></in>)" : ""), "");
    auto& graph = effect->GetLayer(0)->GetInitGraph();
    const unsigned numNodes = name == "Clamp" ? 3 : 2;
    REQUIRE(graph.GetNumNodes() == numNodes);
    CHECK(effect->GetLayer(0)->Commit());

    const auto savedGraph = MakeShared<Graph>(context);
    REQUIRE(graph.SaveGraph(*savedGraph));
    const auto loadedGraph = MakeShared<ParticleGraph>(context);
    REQUIRE(loadedGraph->LoadGraph(*savedGraph));
    REQUIRE(loadedGraph->GetNumNodes() == numNodes);
    CHECK(loadedGraph->GetNode(numNodes - 2)->GetTypeName() == name);
}

TEST_CASE("Particle layer uses Loop and Duration")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const ea::string emit = R"(<node id="1" name="Emit"><in><pin name="count" type="Float" value="1" /></in></node>)";
    const ea::string update = R"(
        <node id="1" name="NormalizedEffectTime"><out><pin name="out" type="Float" /></out></node>
        <node id="2" name="SetAttribute"><in><pin name="" type="Float" node="1" pin="out" /></in>
            <out><pin name="time" type="Float" /></out></node>)";
    const auto scene = MakeShared<Scene>(context);
    const auto runFor5Seconds = [&](ParticleGraphEffect* effect)
    {
        auto emitter = CreateEmitter(scene, effect);
        for (unsigned i = 0; i < 10; ++i)
            emitter->Tick(0.5f);
        return emitter->GetLayer(0);
    };

    // The duration is 1 second by default. A file without the attribute loops.
    auto effect = LoadEffect(context, emit, "", update);
    CHECK(effect->GetLayer(0)->IsLoop());
    auto layer = runFor5Seconds(effect);
    REQUIRE(layer->GetNumActiveParticles() == 10);
    CHECK(layer->GetAttributeValues<float>(0)[0] == 0.5f);

    effect = LoadEffect(context, emit, "", update, "loop=\"false\"");
    CHECK_FALSE(effect->GetLayer(0)->IsLoop());
    layer = runFor5Seconds(effect);
    REQUIRE(layer->GetNumActiveParticles() == 2);
    CHECK(layer->GetAttributeValues<float>(0)[0] == 1.0f);

    // The disabled loop is saved.
    VectorBuffer buffer;
    REQUIRE(effect->Save(buffer));
    buffer.Seek(0);
    const auto loadedEffect = MakeShared<ParticleGraphEffect>(context);
    REQUIRE(loadedEffect->Load(buffer));
    REQUIRE(loadedEffect->GetNumLayers() == 1);
    CHECK_FALSE(loadedEffect->GetLayer(0)->IsLoop());
    CHECK(runFor5Seconds(loadedEffect)->GetNumActiveParticles() == 2);
}

TEST_CASE("BurstTimer starts again after a reset")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto effect = LoadEffect(context, R"(
        <node id="1" name="BurstTimer"><properties><property name="Delay" type="Float" value="0.15" />
            <property name="Interval" type="Float" value="0.1" /><property name="Cycles" type="Int" value="1" /></properties>
            <in><pin name="count" type="Float" value="3" /></in><out><pin name="out" type="Float" /></out></node>
        <node id="2" name="Emit"><in><pin name="count" type="Float" node="1" pin="out" /></in></node>)", "", "");
    const auto scene = MakeShared<Scene>(context);
    auto emitter = CreateEmitter(scene, effect);
    for (unsigned i = 0; i < 2; ++i)
    {
        emitter->Tick(0.1f);
        CHECK(emitter->GetLayer(0)->GetNumActiveParticles() == 0);
        emitter->Tick(0.1f);
        emitter->Tick(0.1f);
        CHECK(emitter->GetLayer(0)->GetNumActiveParticles() == 3);
        emitter->Reset();
    }
}

#ifdef URHO3D_PHYSICS
TEST_CASE("Bounce moves particles in the world space")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto effect = LoadBounceEffect(context);
    const auto scene = MakeShared<Scene>(context);
    scene->CreateComponent<PhysicsWorld>()->SetGravity({0.0f, -10.0f, 0.0f});
    auto floorNode = scene->CreateChild();
    floorNode->SetPosition({0.0f, -0.5f, 0.0f});
    floorNode->CreateComponent<CollisionShape>()->SetBox({100.0f, 1.0f, 100.0f});
    floorNode->CreateComponent<RigidBody>();

    auto emitter = CreateEmitter(scene, effect);
    auto node = emitter->GetNode();
    node->SetPosition({0.0f, 2.0f, 0.0f});
    node->SetRotation(Quaternion(90.0f, Vector3::FORWARD));
    node->SetScale(2.0f);
    auto layer = emitter->GetLayer(0);
    layer->EmitNewParticles(1);
    GetValues<Vector3>(layer, "pos")[0] = Vector3::ZERO;
    GetValues<Vector3>(layer, "vel")[0] = Vector3::ZERO;

    const auto getPosition = [&] { return node->GetWorldTransform() * GetValues<Vector3>(layer, "pos")[0]; };
    const auto getVelocity = [&] { return node->GetWorldTransform() * Vector4(GetValues<Vector3>(layer, "vel")[0], 0.0f); };

    emitter->Tick(0.1f);
    CHECK(getVelocity().Equals({0.0f, -1.0f, 0.0f}, 0.001f));
    CHECK(getPosition().Equals({0.0f, 1.9f, 0.0f}, 0.001f));

    // The particle falls on the floor and comes back.
    for (unsigned i = 0; i < 100 && getVelocity().y_ < 0.0f; ++i)
        emitter->Tick(0.02f);
    CHECK(getVelocity().y_ > 1.0f);
    CHECK(Abs(getVelocity().x_) < 0.01f);
    CHECK(getPosition().y_ > -0.001f);
    CHECK(getPosition().y_ < 0.5f);
    CHECK(Abs(getPosition().x_) < 0.01f);

    // An emitter with zero scale does not make the particle invalid.
    node->SetScale(0.0f);
    emitter->Tick(0.02f);
    CHECK_FALSE(GetValues<Vector3>(layer, "pos")[0].IsNaN());
}
#endif

TEST_CASE("Disabled particle emitter has no drawables in the scene")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto effect = LoadEffect(context, "", "", R"(<node id="1" name="RenderBillboard" />)");
    const auto scene = MakeShared<Scene>(context);
    auto emitter = CreateEmitter(scene, effect);
    CHECK(GetDrawables(scene).size() == 1);

    emitter->SetEnabled(false);
    CHECK(GetDrawables(scene).empty());

    // A new layout does not show the drawables of a disabled emitter.
    effect->GetLayer(0)->SetCapacity(10);
    emitter->Tick(0.1f);
    CHECK(GetDrawables(scene).empty());

    emitter->SetEnabled(true);
    CHECK(GetDrawables(scene).size() == 1);

    emitter->GetNode()->SetEnabled(false);
    CHECK(GetDrawables(scene).empty());

    emitter->GetNode()->SetEnabled(true);
    CHECK(GetDrawables(scene).size() == 1);

    // The emitter is disabled before it gets the effect.
    auto disabledEmitter = scene->CreateChild()->CreateComponent<ParticleGraphEmitter>();
    disabledEmitter->SetEnabled(false);
    disabledEmitter->SetEffect(effect);
    CHECK(GetDrawables(scene).size() == 1);
}

TEST_CASE("Bounding box of mesh particles contains all particles")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    auto model = Tests::CreateSkinnedQuad_Model(context)->ExportModel(ModelViewExportFlag::None, "ParticleGraph/Quad.mdl");
    context->GetSubsystem<ResourceCache>()->AddManualResource(model);
    const BoundingBox modelBox = model->GetBoundingBox();

    const auto effect = LoadEffect(context, "", "", GetAttributeNode(1, "pos", "Vector3") + R"(
        <node id="2" name="Make"><in><pin name="translation" type="Vector3" node="1" pin="pos" />
            <pin name="rotation" type="Quaternion" value="1 0 0 0" /><pin name="scale" type="Vector3" value="1 1 1" /></in>
            <out><pin name="out" type="Matrix3x4" /></out></node>
        <node id="3" name="RenderMesh"><properties><property name="Is Worldspace" type="Bool" value="true" />
            <property name="Model" type="ResourceRef" value="Model;ParticleGraph/Quad.mdl" /></properties>
            <in><pin name="transform" type="Matrix3x4" node="2" pin="out" /></in></node>)");
    const auto scene = MakeShared<Scene>(context);
    auto emitter = CreateEmitter(scene, effect);
    auto layer = emitter->GetLayer(0);
    REQUIRE(GetDrawables(scene).size() == 1);
    auto drawable = GetDrawables(scene)[0];

    layer->EmitNewParticles(2);
    for (const float distance : {100.0f, 200.0f})
    {
        layer->GetAttributeValues<Vector3>(0)[0] = {distance, 0.0f, 0.0f};
        layer->GetAttributeValues<Vector3>(0)[1] = {0.0f, 0.0f, -distance};
        emitter->Tick(0.1f);
        const BoundingBox box = drawable->GetWorldBoundingBox();
        CHECK(box.min_.Equals({modelBox.min_.x_, modelBox.min_.y_, modelBox.min_.z_ - distance}, 0.001f));
        CHECK(box.max_.Equals({modelBox.max_.x_ + distance, modelBox.max_.y_, modelBox.max_.z_}, 0.001f));
    }

    emitter->RemoveAllParticles();
    emitter->Tick(0.1f);
    CHECK(drawable->GetWorldBoundingBox().Defined());
}

TEST_CASE("Particle effect is applied again after a change")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto effect = LoadEffect(context, "", "", R"(<node id="1" name="RenderBillboard" />)");
    const auto scene = MakeShared<Scene>(context);
    auto emitter = CreateEmitter(scene, effect);
    emitter->ApplyEffect();
    CHECK(GetDrawables(scene).size() == 1);

    effect->SetNumLayers(20);
    emitter->ApplyEffect();
    CHECK(GetDrawables(scene).size() == 1);
    emitter->EmitNewParticle(0);
    emitter->Tick(0.1f);
    CHECK(emitter->GetLayer(0)->GetNumActiveParticles() == 1);
}

TEST_CASE("Particle attribute copies all components of IntVector3")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    CHECK(CopyConstantToAttribute<IntVector3>(context, "IntVector3", "1 2 3") == IntVector3(1, 2, 3));
}

TEST_CASE("Particle graph supports plain types and rejects types that own memory")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    CHECK(CopyConstantToAttribute<double>(context, "Double", "1.5") == 1.5);
    const Matrix3x4 matrix{{1.0f, 2.0f, 3.0f}, Quaternion::IDENTITY, 2.0f};
    CHECK(CopyConstantToAttribute<Matrix3x4>(context, "Matrix3x4", matrix.ToString()).Equals(matrix));
    CHECK(CopyConstantToAttribute<Matrix3>(context, "Matrix3", matrix.ToMatrix3().ToString()).Equals(matrix.ToMatrix3()));
    CHECK(CopyConstantToAttribute<Matrix4>(context, "Matrix4", matrix.ToMatrix4().ToString()).Equals(matrix.ToMatrix4()));

    const auto effect = LoadEffect(context, "", "",
        R"(<node id="1" name="Print"><in><pin name="value" type="String" value="text" /></in></node>)");
    CHECK_FALSE(effect->GetLayer(0)->Commit());

    CHECK(CopyConstantToAttribute<Rect>(context, "Rect", "1 2 3 4") == Rect(1.0f, 2.0f, 3.0f, 4.0f));
    CHECK(CopyConstantToAttribute<IntRect>(context, "IntRect", "1 2 3 4") == IntRect(1, 2, 3, 4));

    for (const Variant& value : {Variant{Rect::ZERO}, Variant{DoubleVector3::ZERO}, Variant{VariantCurve{}}})
    {
        const auto constantEffect = MakeShared<ParticleGraphEffect>(context);
        constantEffect->SetNumLayers(1);
        auto constant = MakeShared<ParticleGraphNodes::Constant>(context);
        constant->SetValue(value);
        constantEffect->GetLayer(0)->GetUpdateGraph().Add(constant);
        CHECK(constantEffect->GetLayer(0)->Commit() == (value.GetType() != VAR_VARIANTCURVE));
    }
}

TEST_CASE("Particle uniforms are separate for each name and each emitter")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto effect = LoadEffect(context, "", R"(
        <node id="1" name="GetUniform"><out><pin name="a" type="Float" /></out></node>
        <node id="2" name="GetUniform"><out><pin name="b" type="Float" /></out></node>
        <node id="3" name="SetAttribute"><in><pin name="" type="Float" node="1" pin="a" /></in>
            <out><pin name="a" type="Float" /></out></node>
        <node id="4" name="SetAttribute"><in><pin name="" type="Float" node="2" pin="b" /></in>
            <out><pin name="b" type="Float" /></out></node>)", R"(
        <node id="1" name="SetUniform"><in><pin name="" type="Float" value="7" /></in>
            <out><pin name="b" type="Float" /></out></node>)");
    const auto scene = MakeShared<Scene>(context);
    auto layer1 = CreateEmitter(scene, effect)->GetLayer(0);
    auto layer2 = CreateEmitter(scene, effect)->GetLayer(0);
    layer1->GetUniform(layer1->GetUniformIndex("a", VAR_FLOAT)) = 1.0f;
    layer2->GetUniform(layer2->GetUniformIndex("a", VAR_FLOAT)) = 2.0f;

    layer1->Update(0.1f, true);
    layer1->EmitNewParticles(1);
    layer2->EmitNewParticles(1);
    CHECK(GetValues<float>(layer1, "a")[0] == 1.0f);
    CHECK(GetValues<float>(layer1, "b")[0] == 7.0f);
    CHECK(GetValues<float>(layer2, "a")[0] == 2.0f);
    CHECK(GetValues<float>(layer2, "b")[0] == 0.0f);
}

TEST_CASE("Particle effect reports a failed save")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto effect = LoadEffect(context, "", "", "");
    VectorBuffer buffer;
    CHECK(effect->Save(buffer));

    unsigned char data[16];
    MemoryBuffer smallBuffer(data, sizeof(data));
    CHECK_FALSE(effect->Save(smallBuffer));
}

TEST_CASE("Particle emission starts from zero after a reset")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto effect = LoadEffect(context, "", "", "");
    const auto scene = MakeShared<Scene>(context);
    auto layer = CreateEmitter(scene, effect)->GetLayer(0);
    layer->EmitNewParticles(0.75f);
    layer->Reset();
    layer->EmitNewParticles(0.75f);
    CHECK(layer->GetNumActiveParticles() == 0);

    // A negative count does not block the next emission.
    layer->Reset();
    layer->EmitNewParticles(-10.0f);
    layer->EmitNewParticles(1.0f);
    CHECK(layer->GetNumActiveParticles() == 1);
}

#ifdef URHO3D_PHYSICS
TEST_CASE("Bounce moves particles without a scene")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto effect = LoadBounceEffect(context);
    const auto node = MakeShared<Node>(context);
    auto emitter = node->CreateComponent<ParticleGraphEmitter>();
    emitter->SetEffect(effect);
    auto layer = emitter->GetLayer(0);
    layer->EmitNewParticles(1);
    GetValues<Vector3>(layer, "pos")[0] = Vector3::ZERO;
    GetValues<Vector3>(layer, "vel")[0] = Vector3::ONE;
    emitter->Tick(0.5f);
    CHECK(GetValues<Vector3>(layer, "pos")[0].Equals({0.5f, 0.5f, 0.5f}));
}
#endif

TEST_CASE("Particle layer uses the same pin memory after a second commit")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto effect = LoadEffect(context, "", "", R"(<node id="1" name="EffectTime"><out><pin name="out" type="Float" /></out></node>)");
    auto layer = effect->GetLayer(0);
    REQUIRE(layer->Commit());
    const auto getPinIndex = [&] { return layer->GetUpdateGraph().GetNode(0)->GetPin(0).GetMemoryReference().index_; };
    const unsigned pinIndex = getPinIndex();
    layer->Invalidate();
    REQUIRE(layer->Commit());
    CHECK(getPinIndex() == pinIndex);
}

TEST_CASE("Particle graph with a loop does not load")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto graph = MakeShared<Graph>(context);
    auto first = graph->Create("TimeStepScale")->WithOutput("out");
    auto second = graph->Create("TimeStepScale")->WithInput("x", first->GetOutput("out"), VAR_FLOAT)->WithOutput("out");
    first->WithInput("x", second->GetOutput("out"), VAR_FLOAT);
    CHECK_FALSE(MakeShared<ParticleGraph>(context)->LoadGraph(*graph));
}

TEST_CASE("Particle graph node accepts its pins in any order")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto effect = LoadEffect(context, "", R"(
        <node id="1" name="Subtract"><in><pin name="y" type="Float" value="2" /><pin name="x" type="Float" value="5" /></in>
            <out><pin name="out" /></out></node>
        <node id="2" name="SetAttribute"><in><pin name="" type="Float" node="1" pin="out" /></in>
            <out><pin name="result" type="Float" /></out></node>)", "");
    const auto scene = MakeShared<Scene>(context);
    auto layer = CreateEmitter(scene, effect)->GetLayer(0);
    layer->EmitNewParticles(1);
    REQUIRE(layer->GetNumActiveParticles() == 1);
    CHECK(layer->GetAttributeValues<float>(0)[0] == 3.0f);
}

TEST_CASE("Particle layer limits the duration from a file")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    CHECK(LoadEffect(context, "", "", "", "duration=\"0\"")->GetLayer(0)->GetDuration() > 0.0f);
}

TEST_CASE("Curve node gives the same values as its curve")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    const auto interpolation =
        GENERATE(KeyFrameInterpolation::None, KeyFrameInterpolation::Linear, KeyFrameInterpolation::TensionSpline);
    const bool isLooped = GENERATE(false, true);
    const auto testCurve = [&](auto first, auto second, auto third)
    {
        using T = decltype(first);
        VariantCurve curve;
        curve.interpolation_ = interpolation;
        curve.AddKeyFrame({0.2f, first});
        curve.AddKeyFrame({0.5f, second});
        curve.AddKeyFrame({0.9f, third});
        curve.Commit();

        const auto effect = LoadEffect(context, "", "", GetAttributeNode(1, "t", "Float"));
        auto& graph = effect->GetLayer(0)->GetUpdateGraph();
        auto node = MakeShared<ParticleGraphNodes::Curve>(context);
        node->SetCurve(curve);
        node->SetLooped(isLooped);
        node->SetPinSource(0, 0);
        const unsigned nodeIndex = graph.Add(node);
        auto set = MakeShared<ParticleGraphNodes::SetAttribute>(context);
        set->SetAttributeName("out");
        set->SetAttributeType(GetVariantType<T>());
        set->SetPinSource(1, nodeIndex, 1);
        graph.Add(set);
        effect->GetLayer(0)->Invalidate();

        const auto scene = MakeShared<Scene>(context);
        auto layer = CreateEmitter(scene, effect)->GetLayer(0);
        layer->EmitNewParticles(12);
        for (unsigned i = 0; i < 12; ++i)
            layer->GetAttributeValues<float>(0)[i] = 0.1f * i;
        layer->Update(0.1f, false);
        REQUIRE(layer->GetNumActiveParticles() == 12);
        for (unsigned i = 0; i < 12; ++i)
            CHECK(Variant(layer->GetAttributeValues<T>(1)[i]) == node->Sample(0.1f * i));
    };
    testCurve(1.0f, 5.0f, 2.0f);
    testCurve(Vector3::ZERO, Vector3::ONE, Vector3::UP);
    testCurve(Color::RED, Color::GREEN, Color::BLUE);
    testCurve(Quaternion::IDENTITY, Quaternion(90.0f, Vector3::UP), Quaternion(90.0f, Vector3::RIGHT));
    testCurve(IntVector2(0, 1), IntVector2(10, 20), IntVector2(5, 5));
}
