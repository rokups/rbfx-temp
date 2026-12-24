// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Core/CoreEvents.h>
#include <Urho3D/Input/Input.h>
#include <Urho3D/Input/PointerAdapter.h>

using namespace Urho3D;

TEST_CASE("PointerAdapter reports the left button on mouse up")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto* input = context->GetSubsystem<Input>();
    PointerAdapter adapter(context);
    adapter.SetEnabled(true);

    auto listener = MakeShared<PointerAdapter>(context);
    int upButton = -1;
    listener->SubscribeToEvent(&adapter, E_MOUSEBUTTONUP,
        [&](VariantMap& args) { upButton = args[MouseButtonUp::P_BUTTON].GetInt(); });

    VariantMap args;
    input->SendEvent(E_MOUSEBUTTONDOWN, args);
    input->SendEvent(E_MOUSEBUTTONUP, args);
    CHECK(upButton == MOUSEB_LEFT);
}
