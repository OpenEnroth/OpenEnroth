#include "GoogleTestHelp.h"

#include <gtest/gtest.h>

#ifdef _WINDOWS
#   include <windows.h> // NOLINT: not a C system header.
#   include <tlhelp32.h> // NOLINT: not a C system header.
#   include <winternl.h> // NOLINT: not a C system header.
#endif

#include "Utility/String/Format.h"

void printGoogleTestHelp(char *app) {
    fmt::print(stdout, "\n");

    int argc = 2;
    char help[] = "--help";
    char *argv[] = { app, help, nullptr };
    testing::InitGoogleTest(&argc, argv);
}

#ifdef _WINDOWS
/**
 * @param thread                        Thread to check.
 * @return                              Whether the thread's entry point is in this program's executable. It's in a
 *                                      system library for the threads that Windows starts on its own.
 */
static bool isOwnThread(HANDLE thread) {
    constexpr THREADINFOCLASS ThreadQuerySetWin32StartAddress = static_cast<THREADINFOCLASS>(9); // Not in winternl.h.

    void *start = nullptr;
    NtQueryInformationThread(thread, ThreadQuerySetWin32StartAddress, &start, sizeof(start), nullptr);

    HMODULE module = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       static_cast<LPCWSTR>(start), &module);
    return module == GetModuleHandleW(nullptr);
}
#endif

void waitForLeftoverThreads() {
#ifdef _WINDOWS
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0); // Has the threads of all processes.
    THREADENTRY32 entry = {.dwSize = sizeof(entry)};
    for (BOOL ok = Thread32First(snapshot, &entry); ok; ok = Thread32Next(snapshot, &entry)) {
        if (entry.th32OwnerProcessID != GetCurrentProcessId() || entry.th32ThreadID == GetCurrentThreadId())
            continue;

        HANDLE thread = OpenThread(SYNCHRONIZE | THREAD_QUERY_INFORMATION, FALSE, entry.th32ThreadID);
        if (!thread)
            continue; // Has already ended.

        if (isOwnThread(thread))
            WaitForSingleObject(thread, 1000); // The thread that cleans up after the main thread never ends.
        CloseHandle(thread);
    }
    CloseHandle(snapshot);
#endif
}
