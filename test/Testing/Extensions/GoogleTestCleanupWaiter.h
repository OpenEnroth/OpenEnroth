#pragma once

#include <future>

/**
 * Waits until googletest has freed the data it keeps for a thread that ran tests.
 *
 * On Windows, googletest does this from a detached thread after the one that ran the tests has ended. The process can
 * crash if `main` returns before the detached thread is done. On other platforms this class does nothing.
 */
class GoogleTestCleanupWaiter {
 public:
    /**
     * Waits, unless `watchCurrentThread` was never called. Never returns while the thread that called it is running.
     */
    ~GoogleTestCleanupWaiter();

    /**
     * Makes the destructor wait for googletest's cleanup after the calling thread. Can be called only once.
     */
    void watchCurrentThread();

 private:
    std::future<void *> _cleanupThread;
};
