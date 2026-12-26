#include <gtest/gtest.h>

#include <cassert>

#include "Application/Startup/GameStarter.h"

#include "Engine/Components/Control/EngineController.h"

#include "Testing/Extensions/GoogleTestHelp.h"
#include "Testing/Game/GameTest.h"
#include "Testing/Game/TestController.h"

#include "Library/StackTrace/StackTraceOnCrash.h"
#include "Library/Platform/Application/PlatformApplication.h"
#include "Library/FileSystem/Native/NativeFileSystem.h"

#include "Utility/String/Format.h"
#include "Utility/UnicodeCrt.h"

#include "GameTestOptions.h"

#ifdef _WINDOWS
#   include <windows.h> // NOLINT: not a C system header.
#   include <processsnapshot.h> // NOLINT: not a C system header.
#endif

static int gameTestMain(int argc, char **argv) {
    try {
        StackTraceOnCrash st(nullptr, STACK_TRACE_LOAD_SYMBOLS_ON_CRASH);
        UnicodeCrt _(argc, argv);
        GameTestOptions opts = GameTestOptions::parse(argc, argv);
        if (opts.helpPrinted) {
            printGoogleTestHelp(argv[0]);
            return 1;
        }

        testing::InitGoogleTest(&argc, argv);
        if (opts.listRequested)
            return RUN_ALL_TESTS();

        GameStarter starter(opts);

        int exitCode = 0;
        starter.runInstrumented([&] (EngineController *game) {
            NativeFileSystem tfs(opts.testPath);
            TestController test(game, &tfs, opts.speed);
            GameTest::init(game, &test);
            exitCode = RUN_ALL_TESTS();
        });
        return exitCode;
    } catch (const std::exception &e) {
        // TODO(captainurist): we need a separate test that testing framework terminates correctly if the engine throws.
        fmt::print(stderr, "{}\n", e.what());
        return 1;
    }
}

#ifdef _WINDOWS
/**
 * Waits for the threads that started in this executable and are still running, for up to a second each.
 *
 * Googletest starts a cleanup thread for every thread that used `SCOPED_TRACE` or failed an assertion. It waits for that
 * thread to end and then frees its data, and googletest doesn't wait for it to finish. In a Debug build it can crash if
 * the CRT shuts down in the meantime.
 */
static void waitForLeftoverThreads() {
    HPSS snapshot = nullptr;
    HPSSWALK marker = nullptr;
    PssCaptureSnapshot(GetCurrentProcess(), PSS_CAPTURE_THREADS, 0, &snapshot);
    PssWalkMarkerCreate(nullptr, &marker);
    assert(snapshot && marker);

    PSS_THREAD_ENTRY entry;
    while (PssWalkSnapshot(snapshot, PSS_WALK_THREADS, marker, &entry, sizeof(entry)) == ERROR_SUCCESS) {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           static_cast<LPCWSTR>(entry.Win32StartAddress), &module);
        if (module != GetModuleHandleW(nullptr) || entry.ThreadId == GetCurrentThreadId())
            continue; // The threads that Windows starts on its own start in a system library.

        if (HANDLE thread = OpenThread(SYNCHRONIZE, FALSE, entry.ThreadId)) {
            WaitForSingleObject(thread, 1000); // The main thread's cleanup thread and OpenAL's device watcher never end.
            CloseHandle(thread);
        }
    }

    PssWalkMarkerFree(marker);
    PssFreeSnapshot(GetCurrentProcess(), snapshot);
}
#endif

int platformMain(int argc, char **argv) {
    int exitCode = gameTestMain(argc, argv);
#ifdef _WINDOWS
    waitForLeftoverThreads();
#endif
    return exitCode;
}
