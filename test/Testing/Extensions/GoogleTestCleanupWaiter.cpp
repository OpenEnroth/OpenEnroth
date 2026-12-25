#include "GoogleTestCleanupWaiter.h"

#ifdef _WINDOWS
#   define WIN32_LEAN_AND_MEAN
#   include <Windows.h>
#endif

#include <future>
#include <memory>

GoogleTestCleanupWaiter::~GoogleTestCleanupWaiter() {
#ifdef _WINDOWS
    if (!_cleanupThread.valid())
        return;

    HANDLE thread = _cleanupThread.get();
    WaitForSingleObject(thread, INFINITE);
    CloseHandle(thread);
#endif
}

void GoogleTestCleanupWaiter::watchCurrentThread() {
#ifdef _WINDOWS
    auto promise = std::make_shared<std::promise<void *>>();
    _cleanupThread = promise->get_future();
    _threadData.set(std::shared_ptr<void>(nullptr, [promise] (void *) { // Googletest calls this from its detached thread.
        HANDLE process = GetCurrentProcess();
        HANDLE thread = nullptr;
        DuplicateHandle(process, GetCurrentThread(), process, &thread, SYNCHRONIZE, FALSE, 0);
        promise->set_value(thread);
    }));
#endif
}
