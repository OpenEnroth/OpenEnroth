#include <memory>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/Signals/DeferredCalls.h"
#include "Library/Signals/SignalEndpoint.h"

UNIT_TEST(DeferredCalls, RunInOrder) {
    // Deferred calls should run one at a time, in the order they were deferred.
    SignalEndpoint owner;
    std::vector<int> calls;
    owner.defer([&] { calls.push_back(1); });
    owner.defer([&] { calls.push_back(2); });
    EXPECT_TRUE(deferredCalls().runOne());
    EXPECT_EQ(calls, std::vector<int>({1}));
    EXPECT_TRUE(deferredCalls().runOne());
    EXPECT_FALSE(deferredCalls().runOne());
    EXPECT_EQ(calls, std::vector<int>({1, 2}));
}

UNIT_TEST(DeferredCalls, RunAllStops) {
    // Running all calls should stop once the condition holds, and leave the calls after it for the next run.
    SignalEndpoint owner;
    std::vector<int> calls;
    bool stop = false;
    owner.defer([&] { calls.push_back(1); stop = true; });
    owner.defer([&] { calls.push_back(2); });
    deferredCalls().runAll([&] { return stop; });
    EXPECT_EQ(calls, std::vector<int>({1}));
    deferredCalls().runAll();
    EXPECT_EQ(calls, std::vector<int>({1, 2}));
}

UNIT_TEST(DeferredCalls, OwnerDestroyed) {
    // A deferred call should be dropped when its owner is destroyed before it runs.
    auto owner = std::make_unique<SignalEndpoint>();
    SignalEndpoint other;
    std::vector<int> calls;
    owner->defer([&] { calls.push_back(1); });
    other.defer([&] { calls.push_back(2); });
    owner.reset();
    deferredCalls().runAll();
    EXPECT_EQ(calls, std::vector<int>({2}));
}

UNIT_TEST(DeferredCalls, ClearInput) {
    // Clearing the input should drop the input calls that haven't run, and keep the others.
    SignalEndpoint owner;
    std::vector<int> calls;
    deferredCalls().post(&owner, [&] { calls.push_back(1); }, DEFERRED_CALL_INPUT);
    owner.defer([&] { calls.push_back(2); });
    deferredCalls().clearInput();
    deferredCalls().runAll();
    EXPECT_EQ(calls, std::vector<int>({2}));
}

UNIT_TEST(DeferredCalls, CallDestroysOwner) {
    // A call should be able to destroy its own owner.
    auto owner = std::make_unique<SignalEndpoint>();
    int calls = 0;
    owner->defer([&] { calls++; owner.reset(); });
    deferredCalls().runAll();
    EXPECT_EQ(calls, 1);
    EXPECT_FALSE(owner);
}

UNIT_TEST(DeferredCalls, CallClears) {
    // A call that clears the input should drop the input after it.
    SignalEndpoint owner;
    std::vector<int> calls;
    owner.defer([&] { calls.push_back(1); deferredCalls().clearInput(); });
    deferredCalls().post(&owner, [&] { calls.push_back(2); }, DEFERRED_CALL_INPUT);
    deferredCalls().runAll();
    EXPECT_EQ(calls, std::vector<int>({1}));
}

UNIT_TEST(DeferredCalls, CallDefers) {
    // A call deferred by a running call should run in the same drain, after the calls already waiting.
    SignalEndpoint owner;
    std::vector<int> calls;
    owner.defer([&] { calls.push_back(1); owner.defer([&] { calls.push_back(3); }); });
    owner.defer([&] { calls.push_back(2); });
    deferredCalls().runAll();
    EXPECT_EQ(calls, std::vector<int>({1, 2, 3}));
}

UNIT_TEST(DeferredCalls, NextFrame) {
    // A call deferred to the next frame should wait for the next frame, then run after the calls of this one.
    SignalEndpoint owner;
    std::vector<int> calls;
    deferredCalls().post(&owner, [&] { calls.push_back(2); }, DEFERRED_CALL_NEXT_FRAME);
    owner.defer([&] { calls.push_back(1); });
    deferredCalls().runAll();
    EXPECT_EQ(calls, std::vector<int>({1}));
    deferredCalls().nextFrame();
    deferredCalls().runAll();
    EXPECT_EQ(calls, std::vector<int>({1, 2}));
}

UNIT_TEST(DeferredCalls, NextFrameAfterStop) {
    // The calls left by a stopped run should go before the calls deferred to the next frame.
    SignalEndpoint owner;
    std::vector<int> calls;
    deferredCalls().post(&owner, [&] { calls.push_back(3); }, DEFERRED_CALL_NEXT_FRAME);
    owner.defer([&] { calls.push_back(1); });
    owner.defer([&] { calls.push_back(2); });
    deferredCalls().runAll([&] { return !calls.empty(); });
    EXPECT_EQ(calls, std::vector<int>({1}));
    deferredCalls().nextFrame();
    deferredCalls().runAll();
    EXPECT_EQ(calls, std::vector<int>({1, 2, 3}));
}

UNIT_TEST(DeferredCalls, NextFrameHoldingInput) {
    // Input deferred to the next frame should wait for as long as it's held, and then run in the order it was posted.
    SignalEndpoint owner;
    std::vector<int> calls;
    deferredCalls().post(&owner, [&] { calls.push_back(1); }, DEFERRED_CALL_INPUT | DEFERRED_CALL_NEXT_FRAME);
    deferredCalls().post(&owner, [&] { calls.push_back(2); }, DEFERRED_CALL_NEXT_FRAME);
    deferredCalls().post(&owner, [&] { calls.push_back(3); }, DEFERRED_CALL_INPUT | DEFERRED_CALL_NEXT_FRAME);
    for (int i = 0; i < 2; i++) {
        deferredCalls().nextFrameHoldingInput();
        deferredCalls().runAll();
        EXPECT_EQ(calls, std::vector<int>({2}));
    }
    deferredCalls().nextFrame();
    deferredCalls().runAll();
    EXPECT_EQ(calls, std::vector<int>({2, 1, 3}));
}

UNIT_TEST(DeferredCalls, ClearInputKeepsNextFrame) {
    // Clearing the input should keep the input deferred to the next frame.
    SignalEndpoint owner;
    std::vector<int> calls;
    deferredCalls().post(&owner, [&] { calls.push_back(1); }, DEFERRED_CALL_INPUT | DEFERRED_CALL_NEXT_FRAME);
    deferredCalls().clearInput();
    deferredCalls().nextFrame();
    deferredCalls().runAll();
    EXPECT_EQ(calls, std::vector<int>({1}));
}

UNIT_TEST(DeferredCalls, ClearAllInput) {
    // Clearing all input should drop the input of this frame and the next, and keep the other calls.
    SignalEndpoint owner;
    std::vector<int> calls;
    deferredCalls().post(&owner, [&] { calls.push_back(1); }, DEFERRED_CALL_INPUT);
    deferredCalls().post(&owner, [&] { calls.push_back(2); }, DEFERRED_CALL_INPUT | DEFERRED_CALL_NEXT_FRAME);
    deferredCalls().post(&owner, [&] { calls.push_back(3); }, DEFERRED_CALL_NEXT_FRAME);
    deferredCalls().clearAllInput();
    deferredCalls().runAll();
    deferredCalls().nextFrame();
    deferredCalls().runAll();
    EXPECT_EQ(calls, std::vector<int>({3}));
}

UNIT_TEST(DeferredCalls, OwnerDestroyedBeforeNextFrame) {
    // A call deferred to the next frame should be dropped when its owner is destroyed first.
    auto owner = std::make_unique<SignalEndpoint>();
    int calls = 0;
    deferredCalls().post(owner.get(), [&] { calls++; }, DEFERRED_CALL_NEXT_FRAME);
    owner.reset();
    EXPECT_TRUE(deferredCalls().empty());
    deferredCalls().nextFrame();
    EXPECT_FALSE(deferredCalls().runOne());
    EXPECT_EQ(calls, 0);
}
