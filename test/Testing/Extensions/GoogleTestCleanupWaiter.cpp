#include "GoogleTestCleanupWaiter.h"

#include <gtest/gtest.h>

#include <cassert>
#include <future>

#ifdef _WINDOWS
#   define WIN32_LEAN_AND_MEAN
#   include <Windows.h>

/**
 * When destroyed, puts a handle to the current thread into `thread`. The receiver has to close the handle.
 */
struct CleanupThreadReporter {
    std::promise<void *> thread;

    ~CleanupThreadReporter() { // Googletest calls this from its detached thread.
        thread.set_value(OpenThread(SYNCHRONIZE, FALSE, GetCurrentThreadId()));
    }
};

static testing::internal::ThreadLocal<CleanupThreadReporter> cleanupThreadReporter;
#endif // _WINDOWS

GoogleTestCleanupWaiter::~GoogleTestCleanupWaiter() {
#ifdef _WINDOWS
    if (!_cleanupThread.valid())
        return;

    HANDLE thread = _cleanupThread.get();
    assert(thread);
    WaitForSingleObject(thread, INFINITE);
    CloseHandle(thread);
#endif
}

void GoogleTestCleanupWaiter::watchCurrentThread() {
#ifdef _WINDOWS
    assert(!_cleanupThread.valid());
    _cleanupThread = cleanupThreadReporter.pointer()->thread.get_future();
#endif
}
