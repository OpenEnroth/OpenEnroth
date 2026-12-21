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

UNIT_TEST(DeferredCalls, OwnerDestroyed) {
    // A deferred call should be dropped when its owner is destroyed before it runs.
    auto owner = std::make_unique<SignalEndpoint>();
    SignalEndpoint other;
    std::vector<int> calls;
    owner->defer([&] { calls.push_back(1); });
    other.defer([&] { calls.push_back(2); });
    owner.reset();
    while (deferredCalls().runOne()) {}
    EXPECT_EQ(calls, std::vector<int>({2}));
}

UNIT_TEST(DeferredCalls, Clear) {
    // Clearing should drop the calls that haven't run.
    SignalEndpoint owner;
    int calls = 0;
    owner.defer([&] { calls++; });
    deferredCalls().clear();
    EXPECT_FALSE(deferredCalls().runOne());
    EXPECT_EQ(calls, 0);
}

UNIT_TEST(DeferredCalls, CallDestroysOwner) {
    // A call should be able to destroy its own owner.
    auto owner = std::make_unique<SignalEndpoint>();
    int calls = 0;
    owner->defer([&] { calls++; owner.reset(); });
    while (deferredCalls().runOne()) {}
    EXPECT_EQ(calls, 1);
    EXPECT_FALSE(owner);
}

UNIT_TEST(DeferredCalls, CallClears) {
    // A call that clears the deferred calls should drop the ones after it.
    SignalEndpoint owner;
    std::vector<int> calls;
    owner.defer([&] { calls.push_back(1); deferredCalls().clear(); });
    owner.defer([&] { calls.push_back(2); });
    while (deferredCalls().runOne()) {}
    EXPECT_EQ(calls, std::vector<int>({1}));
}

UNIT_TEST(DeferredCalls, CallDefers) {
    // A call deferred by a running call should run in the same drain, after the calls already waiting.
    SignalEndpoint owner;
    std::vector<int> calls;
    owner.defer([&] { calls.push_back(1); owner.defer([&] { calls.push_back(3); }); });
    owner.defer([&] { calls.push_back(2); });
    while (deferredCalls().runOne()) {}
    EXPECT_EQ(calls, std::vector<int>({1, 2, 3}));
}

UNIT_TEST(DeferredCalls, NextFrame) {
    // A call deferred to the next frame should wait for the next frame, then run after the calls of this one.
    SignalEndpoint owner;
    std::vector<int> calls;
    owner.deferNextFrame([&] { calls.push_back(2); });
    owner.defer([&] { calls.push_back(1); });
    while (deferredCalls().runOne()) {}
    EXPECT_EQ(calls, std::vector<int>({1}));
    deferredCalls().nextFrame();
    while (deferredCalls().runOne()) {}
    EXPECT_EQ(calls, std::vector<int>({1, 2}));
}

UNIT_TEST(DeferredCalls, ClearKeepsNextFrame) {
    // Clearing should drop only this frame's calls, clearing all should drop the next frame's too.
    SignalEndpoint owner;
    std::vector<int> calls;
    owner.defer([&] { calls.push_back(1); });
    owner.deferNextFrame([&] { calls.push_back(2); });
    deferredCalls().clear();
    EXPECT_FALSE(deferredCalls().empty());
    owner.defer([&] { calls.push_back(3); });
    deferredCalls().clearAll();
    EXPECT_TRUE(deferredCalls().empty());
    deferredCalls().nextFrame();
    EXPECT_FALSE(deferredCalls().runOne());
    EXPECT_TRUE(calls.empty());
}

UNIT_TEST(DeferredCalls, OwnerDestroyedBeforeNextFrame) {
    // A call deferred to the next frame should be dropped when its owner is destroyed first.
    auto owner = std::make_unique<SignalEndpoint>();
    int calls = 0;
    owner->deferNextFrame([&] { calls++; });
    owner.reset();
    EXPECT_TRUE(deferredCalls().empty());
    deferredCalls().nextFrame();
    EXPECT_FALSE(deferredCalls().runOne());
    EXPECT_EQ(calls, 0);
}
