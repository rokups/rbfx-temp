// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Core/Signal.h>

TEST_CASE("PrioritySignal runs handlers subscribed during a call from the next call")
{
    auto receiver = MakeShared<RefCounted>();
    PrioritySignal<void()> signal;

    unsigned numCalls = 0;
    signal.Subscribe(receiver.Get(), 0, [&](RefCounted*)
    {
        signal.Subscribe(receiver.Get(), 1, [&](RefCounted*) { ++numCalls; });
        return false;
    });

    signal(nullptr);
    REQUIRE(numCalls == 0);

    signal(nullptr);
    REQUIRE(numCalls == 1);
}

TEST_CASE("Signal handler can subscribe to the same signal")
{
    auto receiver = MakeShared<RefCounted>();
    Signal<void()> signal;

    ea::vector<int> calls;
    signal.Subscribe(receiver.Get(), [&, value = 1](RefCounted*)
    {
        for (unsigned i = 0; i < 100; ++i)
            signal.Subscribe(receiver.Get(), [&](RefCounted*) { calls.push_back(2); });
        calls.push_back(value);
        return false;
    });

    // New handlers run in the current call, after the handler that subscribed them
    ea::vector<int> expectedCalls(101, 2);
    expectedCalls[0] = 1;
    signal(nullptr);
    REQUIRE(calls == expectedCalls);

    calls.clear();
    signal(nullptr);
    REQUIRE(calls == ea::vector<int>(100, 2));
}

TEST_CASE("PrioritySignal calls equal priorities in subscription order")
{
    auto receiver = MakeShared<RefCounted>();
    PrioritySignal<void()> signal;

    ea::vector<int> calls;
    for (const auto& [priority, value] : {ea::make_pair(0, 2), ea::make_pair(1, 1), ea::make_pair(0, 3)})
        signal.Subscribe(receiver.Get(), priority, [&, value = value](RefCounted*) { calls.push_back(value); });

    signal(nullptr);
    REQUIRE(calls == ea::vector<int>{1, 2, 3});
}
