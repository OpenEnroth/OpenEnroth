#include <memory>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/Signals/DeferredCalls.h"
#include "Library/Signals/Object.h"

UNIT_TEST(DeferredCalls, RunInOrder) {
    // Deferred calls should run one at a time, in the order they were deferred.
    Object owner;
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
    auto owner = std::make_unique<Object>();
    Object other;
    std::vector<int> calls;
    owner->defer([&] { calls.push_back(1); });
    other.defer([&] { calls.push_back(2); });
    owner.reset();
    while (deferredCalls().runOne()) {}
    EXPECT_EQ(calls, std::vector<int>({2}));
}

UNIT_TEST(DeferredCalls, Clear) {
    // Clearing should drop the calls that haven't run.
    Object owner;
    int calls = 0;
    owner.defer([&] { calls++; });
    deferredCalls().clear();
    EXPECT_FALSE(deferredCalls().runOne());
    EXPECT_EQ(calls, 0);
}
