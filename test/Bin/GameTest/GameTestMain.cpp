#include <chrono>
#include <thread>

#include <gtest/gtest.h>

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

        int exitCode = 0;
        {
            GameStarter starter(opts);
            starter.runInstrumented([&] (EngineController *game) {
                NativeFileSystem tfs(opts.testPath);
                TestController test(game, &tfs, opts.speed);
                GameTest::init(game, &test);
                exitCode = RUN_ALL_TESTS();
            });
        }

#ifdef _DEBUG
        // Googletest's cleanup threads can still be running here, and they crash if the Debug CRT shuts down under them.
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
#endif
        return exitCode;
    } catch (const std::exception &e) {
        // TODO(captainurist): we need a separate test that testing framework terminates correctly if the engine throws.
        fmt::print(stderr, "{}\n", e.what());
        return 1;
    }
}
