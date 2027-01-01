#include <gtest/gtest.h>

#include <chrono>
#include <thread>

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

int platformMain(int argc, char **argv) {
    int exitCode = 0;
    try {
        StackTraceOnCrash st(nullptr, STACK_TRACE_LOAD_SYMBOLS_ON_CRASH);
        UnicodeCrt _(argc, argv);
        GameTestOptions opts = GameTestOptions::parse(argc, argv);
        if (opts.exitRequested) {
            printGoogleTestHelp(argv[0]);
            return 0;
        }

        testing::InitGoogleTest(&argc, argv);
        if (opts.listRequested)
            return RUN_ALL_TESTS();

        GameStarter starter(opts);
        starter.runInstrumented([&] (EngineController *game) {
            NativeFileSystem tfs(opts.testPath);
            TestController test(game, &tfs, opts.speed);
            GameTest::init(game, &test);
            exitCode = RUN_ALL_TESTS();
        });
    } catch (const std::exception &e) {
        // TODO(captainurist): we need a separate test that testing framework terminates correctly if the engine throws.
        fmt::print(stderr, "{}\n", e.what());
        exitCode = 1;
    }

#if defined(_WINDOWS) && defined(_DEBUG)
    // We run the tests in a separate thread, and it ends right before the process does. That wakes up googletest's
    // cleanup thread, which then crashes if the Windows Debug CRT shuts down under it. With the tests in the main
    // thread it would never wake up. The release CRT doesn't shut down on exit.
    //
    // There are better ways to fix this, like explicitly waiting for that thread to end. But googletest gives us no
    // access to it, so we'd have to go through all threads of the process to find it. That's too much code for
    // something that a simple sleep can replace. The thread needed 74 ms at most on a busy CI runner.
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
#endif
    return exitCode;
}
