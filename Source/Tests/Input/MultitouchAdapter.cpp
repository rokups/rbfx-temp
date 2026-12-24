// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Input/Input.h>
#include <Urho3D/Input/InputEvents.h>
#include <Urho3D/Input/MultitouchAdapter.h>

using namespace Urho3D;

namespace
{
// A headless Input gets no touches from SDL. Write them to the private map.
struct Touches
{
    friend auto GetMember(Touches);
};
template <class Tag, auto Member> struct Access
{
    friend auto GetMember(Tag) { return Member; }
};
template struct Access<Touches, &Input::touches_>;

void BeginTouch(Input* input, int id)
{
    (input->*GetMember(Touches{}))[id].touchID_ = id;
    VariantMap args{{TouchBegin::P_TOUCHID, id}};
    input->SendEvent(E_TOUCHBEGIN, args);
}
} // namespace

TEST_CASE("MultitouchAdapter lets an event handler disable it")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto* input = context->GetSubsystem<Input>();
    MultitouchAdapter adapter(context);
    adapter.SetEnabled(true);

    ea::optional<MultitouchEventType> disableAt;
    bool enableAgain = false;
    unsigned numFingers = 0;
    auto listener = MakeShared<MultitouchAdapter>(context);
    listener->SubscribeToEvent(&adapter, E_MULTITOUCH, [&](VariantMap& args)
    {
        const auto type = static_cast<MultitouchEventType>(args[Multitouch::P_EVENTTYPE].GetInt());
        if (type == MULTITOUCH_BEGIN)
            numFingers = args[Multitouch::P_NUMFINGERS].GetUInt();
        if (type == disableAt)
        {
            disableAt = ea::nullopt;
            adapter.SetEnabled(false);
            if (enableAgain)
                adapter.SetEnabled(true);
        }
    });

    const auto endTouch = [&](int id)
    {
        VariantMap args{{TouchEnd::P_TOUCHID, id}};
        input->SendEvent(E_TOUCHEND, args);
    };

    for (const bool again : {false, true})
    {
        enableAgain = again;
        disableAt = MULTITOUCH_END;
        BeginTouch(input, 0);
        endTouch(0);
        adapter.SetEnabled(true);

        numFingers = 0;
        BeginTouch(input, 1);
        CHECK(numFingers == 1);
        endTouch(1);
    }

    enableAgain = false;
    BeginTouch(input, 0);
    disableAt = MULTITOUCH_CANCEL;
    BeginTouch(input, 1);
    adapter.SetEnabled(true);

    numFingers = 0;
    BeginTouch(input, 2);
    CHECK(numFingers == 1);

    (input->*GetMember(Touches{})).clear();
}
