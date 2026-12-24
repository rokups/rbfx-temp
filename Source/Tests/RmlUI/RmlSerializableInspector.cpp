// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "RmlUtils.h"

#include <Urho3D/RmlUI/RmlSerializableInspector.h>
#include <Urho3D/RmlUI/RmlUI.h>
#include <Urho3D/Scene/Scene.h>

#include <RmlUi/Core/Context.h>

namespace
{

class TestInspector : public RmlSerializableInspector
{
    URHO3D_OBJECT(TestInspector, RmlSerializableInspector);

public:
    using RmlSerializableInspector::IsVariableDirty;
    using RmlSerializableInspector::RmlSerializableInspector;
    using RmlSerializableInspector::Update;
};

} // namespace

TEST_CASE("RmlSerializableInspector dirties the attributes only on a change")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    Tests::ScopedRmlFiles files(context);
    if (!context->IsReflected<TestInspector>())
        context->AddFactoryReflection<TestInspector>();

    auto scene = MakeShared<Scene>(context);
    Node* node = scene->CreateChild();
    auto inspector = node->CreateComponent<TestInspector>();
    inspector->SetResource("rmltest://test.rml");
    Node* target = scene->CreateChild();
    inspector->Connect(target);

    Rml::Context* rmlContext = inspector->GetUI()->GetRmlContext();
    const auto step = [&]
    {
        rmlContext->Update();
        inspector->Update(0.0f);
        return inspector->IsVariableDirty("attributes");
    };

    step();
    CHECK_FALSE(step());

    target->SetEnabled(false);
    CHECK(step());
}
