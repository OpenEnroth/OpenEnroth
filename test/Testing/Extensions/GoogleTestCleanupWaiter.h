#pragma once

#include <gtest/gtest.h>

#include <future>
#include <memory>

/**
 * Waits until googletest has freed the data it keeps for a thread that ran tests.
 *
 * On Windows, googletest does this from a detached thread after the one that ran the tests has ended. The process can
 * crash if `main` returns before the detached thread is done. On other platforms this class does nothing.
 */
class GoogleTestCleanupWaiter {
 public:
    /**
     * Does the waiting. Never returns if the thread that called `watchCurrentThread` keeps running.
     */
    ~GoogleTestCleanupWaiter();

    /**
     * Call this once, from the thread that runs the tests.
     */
    void watchCurrentThread();

 private:
    testing::internal::ThreadLocal<std::shared_ptr<void>> _threadData;
    std::future<void *> _cleanupThread;
};
