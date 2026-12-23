// Copyright (c) 2026-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Core/WorkQueue.h>

#include <array>
#include <chrono>
#include <random>
#include <thread>

namespace
{

using SharedAtomicBool = ea::shared_ptr<std::atomic_bool>;

void PostRepeatedTask(WorkQueue* workQueue, SharedAtomicBool isRunning)
{
    workQueue->PostTask([workQueue, isRunning]()
    {
        using namespace std::chrono_literals;
        std::this_thread::sleep_for(1ms);

        if (isRunning->load(std::memory_order_relaxed))
            PostRepeatedTask(workQueue, isRunning);
    }, TaskPriority::High);
}

} // namespace

TEST_CASE("WorkQueue tasks are waitable and completion token is reusable")
{
    using namespace std::chrono_literals;

    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto* workQueue = context->GetSubsystem<WorkQueue>();

    // Emulate background load
    SharedAtomicBool isRunning = ea::make_shared<std::atomic_bool>(true);
    for (unsigned i = 0; i < 32; ++i)
        PostRepeatedTask(workQueue, isRunning);

    // Create completion tokens
    constexpr unsigned NumTasks = 32;
    std::array<WorkCompletionToken, NumTasks> completionTokens;
    for (auto& token : completionTokens)
        token = WorkQueue::CreateCompletionToken();

    // Check that completion tokens work as expected
    for (unsigned iteration = 0; iteration < 100; ++iteration)
    {
        std::atomic_uint completedTasks{};
        for (const auto& token : completionTokens)
        {
            workQueue->PostTask([&completedTasks]
            {
                std::this_thread::sleep_for(5ms);
                completedTasks.fetch_add(1, std::memory_order_relaxed);
            }, TaskPriority::High, token);
        }

        for (const auto& token : completionTokens)
            workQueue->CompleteTask(token);

        CHECK(completedTasks.load(std::memory_order_relaxed) == NumTasks);
    }

    // Graceful shutdown
    isRunning->store(false, std::memory_order_relaxed);
    workQueue->CompleteAll();
}

TEST_CASE("WorkQueue without threads runs tasks posted by other tasks")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    // Queue which is not initialized has no worker threads
    auto workQueue = MakeShared<WorkQueue>(context);

    unsigned numExecutedTasks = 0;
    for (unsigned i = 0; i < 4; ++i)
    {
        workQueue->PostTask([&]
        {
            for (unsigned j = 0; j < 100; ++j)
                workQueue->PostTask([&] { ++numExecutedTasks; }, TaskPriority::Low);
            ++numExecutedTasks;
        }, TaskPriority::Low);
    }

    workQueue->CompleteAll();
    REQUIRE(numExecutedTasks == 404);
}

TEST_CASE("WorkQueue supports nested parallel loops")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto* workQueue = context->GetSubsystem<WorkQueue>();

    for (unsigned iteration = 0; iteration < 100; ++iteration)
    {
        std::atomic_uint numProcessed{};
        ForEachParallel(workQueue, 1u, 32u, [&](unsigned beginIndex, unsigned endIndex)
        {
            for (unsigned i = beginIndex; i < endIndex; ++i)
            {
                ForEachParallel(workQueue, 1u, 32u,
                    [&](unsigned begin, unsigned end) { numProcessed.fetch_add(end - begin); });
            }
        });
        REQUIRE(numProcessed == 32 * 32);
    }
}

TEST_CASE("WorkQueue CompleteAll waits for tasks posted by main thread tasks")
{
    using namespace std::chrono_literals;

    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto* workQueue = context->GetSubsystem<WorkQueue>();

    std::atomic_bool completed{};
    workQueue->PostDelayedTaskForMainThread([&]
    {
        workQueue->PostTask([&]
        {
            std::this_thread::sleep_for(20ms);
            completed = true;
        }, TaskPriority::Low);
    });

    workQueue->CompleteAll();
    REQUIRE(completed);

    // Immediate task runs only in the main thread update and posts a pool task from there
    completed = false;
    workQueue->PostTask([&]
    {
        workQueue->PostTask([&]
        {
            std::this_thread::sleep_for(20ms);
            completed = true;
        }, TaskPriority::Low);
    }, TaskPriority::Immediate);

    workQueue->CompleteAll();
    REQUIRE(completed);
}

TEST_CASE("Deprecated WorkQueue functions run each task one time")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto workQueue = context->GetSubsystem<WorkQueue>();

    std::atomic<unsigned> numWorkerCalls{};
    std::atomic<unsigned> numMainThreadCalls{};
    for (unsigned i = 0; i < 1000; ++i)
    {
        workQueue->AddWorkItem([&](unsigned)
        {
            ++numWorkerCalls;
            workQueue->CallFromMainThread([&](unsigned) { ++numMainThreadCalls; });
        });
    }
    workQueue->Complete(0);

    CHECK(numWorkerCalls == 1000);
    CHECK(numMainThreadCalls == 1000);
}
