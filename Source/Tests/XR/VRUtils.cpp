// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#if URHO3D_XR

#include <Urho3D/Scene/Scene.h>
#include <Urho3D/XR/VRUtils.h>
#include <Urho3D/XR/VirtualReality.h>

namespace
{

class TestBinding : public XRBinding
{
public:
    TestBinding(Context* context, VariantType type)
        : XRBinding(context, "Test", "Test", VRHand::Left, type, false, false)
    {
        active_ = true;
        isBound_ = true;
    }

    void Set(const Variant& value) { storedData_ = value; }
};

} // namespace

TEST_CASE("ButtonShortOrLongPress reports a short and a long press")
{
    int code = 0;
    float time = 0.0f;
    bool done = false;
    const auto update = [&](int next) { return ButtonShortOrLongPress(1, &code, &time, &done, next, 0.4f, 2.0f, 1.0f); };

    // Short press.
    CHECK(update(1) == 0);
    CHECK(update(1) == 0);
    CHECK(update(0) == 1);
    CHECK(update(0) == 0);

    // Held for longer than the short press window.
    for (int i = 0; i < 4; ++i)
        CHECK(update(1) == 0);
    CHECK(update(0) == 0);

    // Long press. The release is not a short press.
    for (int i = 0; i < 6; ++i)
        CHECK(update(1) == 0);
    CHECK(update(1) == 2);
    CHECK(update(1) == 0);
    CHECK(update(0) == 0);
}

TEST_CASE("GrabLocomotion returns the movement of the hand")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto scene = MakeShared<Scene>(context);
    Node* hand = scene->CreateChild("Hand");
    hand->SetPosition({1.0f, 2.0f, 3.0f});
    CHECK(GrabLocomotion(hand) == Vector3::ZERO);

    hand->SetVar("PreviousTransformWorld", hand->GetWorldTransform());
    hand->SetPosition({2.0f, 2.0f, 1.0f});
    CHECK(GrabLocomotion(hand).Equals({1.0f, 0.0f, -2.0f}));
}

#endif
