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

/// VR system that has only a hand aim pose.
class TestVR : public VirtualReality
{
public:
    using VirtualReality::VirtualReality;
    using VirtualReality::SetCurrentActionSet;

    Matrix3x4 aim_{Matrix3x4::IDENTITY};

    bool InitializeSession(const VRSessionParameters&) override { return false; }
    void ShutdownSession() override {}
    VRRuntime GetRuntime() const override { return VRRuntime::OpenXR; }
    const char* GetRuntimeName() const override { return "Test"; }
    void TriggerHaptic(VRHand, float, float, float) override {}
    Matrix3x4 GetHandTransform(VRHand) const override { return Matrix3x4::IDENTITY; }
    Matrix3x4 GetHandAimTransform(VRHand) const override { return aim_; }
    Ray GetHandAimRay(VRHand) const override { return {}; }
    void GetHandVelocity(VRHand, Vector3*, Vector3*) const override {}
    Matrix3x4 GetHeadTransform() const override { return Matrix3x4::IDENTITY; }
    Matrix3x4 GetEyeLocalTransform(VREye) const override { return Matrix3x4::IDENTITY; }
    Matrix4 GetProjection(VREye, float, float) const override { return Matrix4::IDENTITY; }
    bool IsConnected() const override { return true; }
    bool IsRunning() const override { return true; }
    bool IsVisible() const override { return true; }
    bool IsFocused() const override { return true; }
    void SetCurrentActionSet(SharedPtr<XRActionGroup>) override {}
};

/// Registers TestVR for the time of one test.
struct TestRig
{
    SharedPtr<Context> context_ = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    SharedPtr<TestVR> vr_ = MakeShared<TestVR>(context_);
    SharedPtr<Scene> scene_ = MakeShared<Scene>(context_);
    Node* rig_ = scene_->CreateChild("Rig");
    SharedPtr<TestBinding> stick_ = MakeShared<TestBinding>(context_, VAR_VECTOR2);

    TestRig() { context_->RegisterSubsystem(vr_, VirtualReality::GetTypeStatic()); }
    ~TestRig() { context_->RemoveSubsystem(VirtualReality::GetTypeStatic()); }

    Vector3 Aim(const Vector2& stick)
    {
        stick_->Set(stick);
        return SmoothLocomotionAim(rig_, stick_, VRHand::Left, 0.2f);
    }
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

TEST_CASE("SmoothLocomotionAim moves in the direction of the stick")
{
    TestRig rig;
    CHECK(rig.Aim({0.0f, 1.0f}).Equals(Vector3::FORWARD));
    CHECK(rig.Aim({0.0f, -1.0f}).Equals(Vector3::BACK));
    CHECK(rig.Aim({1.0f, 0.0f}).Equals(Vector3::RIGHT));
    CHECK(rig.Aim({-1.0f, 0.0f}).Equals(Vector3::LEFT));
    CHECK(rig.Aim({1.0f, -1.0f}).Equals({1.0f, 0.0f, -1.0f}));
}

TEST_CASE("SmoothLocomotionAim follows the rotation of the rig and of the hand")
{
    TestRig rig;
    // The position of the hand does not change the direction.
    rig.vr_->aim_ = Matrix3x4{{0.3f, 1.2f, 0.5f}, Quaternion::IDENTITY, 1.0f};
    CHECK(rig.Aim({0.0f, 1.0f}).Equals(Vector3::FORWARD));

    for (const float yaw : {90.0f, 180.0f, 270.0f})
    {
        const Quaternion rotation{yaw, Vector3::UP};
        rig.rig_->SetRotation(rotation);
        CHECK(rig.Aim({0.0f, 1.0f}).Equals(rotation * Vector3::FORWARD));
        CHECK(rig.Aim({1.0f, 0.0f}).Equals(rotation * Vector3::RIGHT));
    }

    // Hand turned left by 90 degrees on a rig turned right by 90 degrees.
    rig.rig_->SetRotation({90.0f, Vector3::UP});
    rig.vr_->aim_ = Matrix3x4{{0.3f, 1.2f, 0.5f}, Quaternion{-90.0f, Vector3::UP}, 1.0f};
    CHECK(rig.Aim({0.0f, 1.0f}).Equals(Vector3::FORWARD));
}

TEST_CASE("SmoothLocomotionAim starts at zero speed at the dead zone")
{
    TestRig rig;
    CHECK(rig.Aim({0.1f, -0.1f}).Equals(Vector3::ZERO));
    CHECK(rig.Aim({0.0f, 0.2001f}).Length() < 0.001f);
    CHECK(rig.Aim({0.0f, 0.6f}).Equals({0.0f, 0.0f, 0.5f}));
    CHECK(rig.Aim({-0.6f, 0.0f}).Equals({-0.5f, 0.0f, 0.0f}));
}

TEST_CASE("VR button and d-pad helpers")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto position = MakeShared<TestBinding>(context, VAR_VECTOR2);
    auto click = MakeShared<TestBinding>(context, VAR_BOOL);
    click->Set(true);

    // Codes are clockwise from the top: up, right, down, left, center.
    const ea::pair<Vector2, int> directions[]{
        {{0.0f, 1.0f}, 1}, {{1.0f, 0.0f}, 2}, {{0.0f, -1.0f}, 3}, {{-1.0f, 0.0f}, 4}};
    for (const auto& [stick, code] : directions)
    {
        position->Set(stick);
        CHECK(JoystickAsDPad(position, 0.2f) == code);
        CHECK(TrackpadAsDPad(position, click, 0.2f) == code);
    }
    position->Set(Vector2{0.1f, 0.1f});
    CHECK(JoystickAsDPad(position, 0.2f) == 0);
    CHECK(TrackpadAsDPad(position, click, 0.2f) == 5);

    // Up is 1. The side toward the body is 2.
    position->Set(Vector2{0.0f, 1.0f});
    CHECK(TrackpadAsTwoButton(position, click, 0.2f, VRHand::Left) == 1);
    position->Set(Vector2{1.0f, 0.0f});
    CHECK(TrackpadAsTwoButton(position, click, 0.2f, VRHand::Left) == 2);
    CHECK(TrackpadAsTwoButton(position, click, 0.2f, VRHand::Right) == 0);
    position->Set(Vector2{0.0f, -1.0f});
    CHECK(TrackpadAsTwoButton(position, click, 0.2f, VRHand::Left, true) == 2);

    int code = 0;
    CHECK_FALSE(ButtonClicked(1, &code, 1));
    CHECK(ButtonClicked(1, &code, 0));

    float time = 0.0f;
    bool done = false;
    const auto hold = [&] { return ButtonLongPress(1, &code, &time, &done, 1, 0.6f, 1.0f); };
    CHECK_FALSE(hold());
    CHECK_FALSE(hold());
    CHECK(hold());
    CHECK_FALSE(hold());

    code = 0;
    time = 0.0f;
    const auto tap = [&](int next) { return ButtonTapOrHold(1, &code, &time, next, 0.6f, 1.0f); };
    CHECK(tap(1) == 0);
    CHECK(tap(0) == 1);
    CHECK(tap(1) == 0);
    CHECK(tap(1) == 0);
    CHECK(tap(1) == 0);
    CHECK(tap(1) == 2);
}

#endif
