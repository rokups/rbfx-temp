// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Input/InputEvents.h>
#include <Urho3D/UI/ScrollView.h>
#include <Urho3D/UI/UI.h>

namespace
{

/// Focused 100x100 view with tall content in the top left corner of the UI.
struct TestView
{
    TestView()
        : context_(Tests::GetOrCreateContext(Tests::CreateCompleteContext))
        , view_(MakeShared<ScrollView>(context_))
    {
        auto ui = context_->GetSubsystem<UI>();
        ui->GetRoot()->AddChild(view_);
        view_->SetSize(100, 100);
        auto content = MakeShared<UIElement>(context_);
        content->SetFixedSize(100, 10000);
        view_->SetContentElement(content);
        ui->SetFocusElement(view_);
    }

    ~TestView() { view_->Remove(); }

    void Touch(StringHash eventType, const IntVector2& position, int dy = 0)
    {
        using namespace TouchMove;
        VariantMap eventData{{P_TOUCHID, 0}, {P_X, position.x_}, {P_Y, position.y_}, {P_DX, 0}, {P_DY, dy}};
        view_->SendEvent(eventType, eventData);
    }

    SharedPtr<Context> context_;
    SharedPtr<ScrollView> view_;
};

} // namespace

TEST_CASE("ScrollView ignores a touch that begins outside")
{
    TestView test;

    test.Touch(E_TOUCHBEGIN, {500, 500});
    test.Touch(E_TOUCHMOVE, {500, 480}, -20);
    test.view_->Update(1.0f / 60.0f);
    CHECK(test.view_->GetViewPosition().y_ == 0);

    test.Touch(E_TOUCHBEGIN, {50, 50});
    test.Touch(E_TOUCHMOVE, {50, 30}, -20);
    test.view_->Update(1.0f / 60.0f);
    CHECK(test.view_->GetViewPosition().y_ == 20);
    test.Touch(E_TOUCHEND, {50, 30});
}

TEST_CASE("ScrollView does not add up small taps")
{
    TestView test;
    test.view_->SetAutoDisableChildren(true);
    test.view_->SetAutoDisableThreshold(25.0f);
    auto panel = test.view_->GetScrollPanel();

    for (unsigned i = 0; i < 3; ++i)
    {
        test.Touch(E_TOUCHBEGIN, {50, 50});
        test.Touch(E_TOUCHMOVE, {50, 47}, -3);
        CHECK(panel->IsEnabled());
        test.Touch(E_TOUCHEND, {50, 47});
    }
}

TEST_CASE("ScrollView fling distance does not depend on the frame rate")
{
    const auto fling = [](float fps)
    {
        TestView test;
        test.Touch(E_TOUCHBEGIN, {50, 90});
        test.Touch(E_TOUCHMOVE, {50, 70}, -20);
        test.Touch(E_TOUCHEND, {50, 70});
        for (unsigned i = 0; i < static_cast<unsigned>(fps); ++i)
            test.view_->Update(1.0f / fps);
        return test.view_->GetViewPosition().y_;
    };

    const int reference = fling(60.0f);
    CHECK(reference > 300);
    CHECK(Abs(fling(30.0f) - reference) < reference / 20);
    CHECK(Abs(fling(144.0f) - reference) < reference / 20);
}
