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

TEST_CASE("PointerAdapter releases the button when it stops the mouse events")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto* input = context->GetSubsystem<Input>();
    VariantMap args;

    PointerAdapter adapter(context);
    adapter.SetEnabled(true);
    input->SendEvent(E_MOUSEBUTTONDOWN, args);
    adapter.SetEnabled(false);
    CHECK_FALSE(adapter.IsButtonDown());

    adapter.SetEnabled(true);
    input->SendEvent(E_MOUSEBUTTONDOWN, args);
    adapter.SetSubscriptionMask(PointerAdapterMask::Keyboard);
    CHECK_FALSE(adapter.IsButtonDown());

    // The handler of the release can destroy the adapter.
    auto temporary = ea::make_unique<PointerAdapter>(context);
    temporary->SetEnabled(true);
    input->SendEvent(E_MOUSEBUTTONDOWN, args);
    auto listener = MakeShared<PointerAdapter>(context);
    listener->SubscribeToEvent(temporary.get(), E_MOUSEBUTTONUP, [&](VariantMap&) { temporary.reset(); });
    temporary->SetEnabled(false);
    CHECK_FALSE(temporary);
}

TEST_CASE("PointerAdapter ignores mouse buttons without the Mouse mask")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto* input = context->GetSubsystem<Input>();
    PointerAdapter adapter(context);
    adapter.SetEnabled(true);
    adapter.SetSubscriptionMask(PointerAdapterMask::Keyboard);

    VariantMap args;
    input->SendEvent(E_MOUSEBUTTONDOWN, args);
    CHECK_FALSE(adapter.IsButtonDown());
}

TEST_CASE("PointerAdapter limits the movement to the cursor speed")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto* input = context->GetSubsystem<Input>();
    PointerAdapter adapter(context);
    adapter.SetEnabled(true);
    adapter.SetCursorSpeed(10.0f);
    CHECK(adapter.GetCursorVelocity() == 10.0f);
    const IntVector2 start = adapter.GetPointerPosition();

    VariantMap args;
    args[KeyDown::P_SCANCODE] = SCANCODE_RIGHT;
    input->SendEvent(E_KEYDOWN, args);

    VariantMap update;
    update[Update::P_TIMESTEP] = 1.0f;
    input->SendEvent(E_UPDATE, update);

    const IntVector2 delta = adapter.GetPointerPosition() - start;
    CHECK(delta.x_ > 0);
    CHECK(delta.x_ <= 10);
}

TEST_CASE("PointerAdapter limits the speed of a diagonal movement")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto* input = context->GetSubsystem<Input>();
    PointerAdapter adapter(context);
    adapter.SetEnabled(true);
    const IntVector2 start = adapter.GetPointerPosition();

    VariantMap args;
    args[KeyDown::P_SCANCODE] = SCANCODE_RIGHT;
    input->SendEvent(E_KEYDOWN, args);
    args[KeyDown::P_SCANCODE] = SCANCODE_DOWN;
    input->SendEvent(E_KEYDOWN, args);

    VariantMap update;
    update[Update::P_TIMESTEP] = 1.0f;
    input->SendEvent(E_UPDATE, update);

    const Vector2 delta = (adapter.GetPointerPosition() - start).ToVector2();
    CHECK(delta.x_ > 0.0f);
    CHECK(delta.Length() <= adapter.GetCursorVelocity());
}
