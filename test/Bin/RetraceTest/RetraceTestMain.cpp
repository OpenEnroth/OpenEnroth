#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "Application/Startup/GameStarter.h"

#include "Testing/Extensions/GoogleTestCleanupWaiter.h"
#include "Testing/Extensions/GoogleTestHelp.h"

#include "Library/StackTrace/StackTraceOnCrash.h"

#include "Utility/String/Format.h"
#include "Utility/System/Fs.h"
#include "Utility/UnicodeCrt.h"

#include "RetraceTest.h"
#include "RetraceTestOptions.h"

int platformMain(int argc, char **argv) {
    try {
        StackTraceOnCrash st(nullptr, STACK_TRACE_LOAD_SYMBOLS_ON_CRASH);
        UnicodeCrt _(argc, argv);
        RetraceTestOptions opts = RetraceTestOptions::parse(argc, argv);
        if (opts.helpPrinted) {
            printGoogleTestHelp(argv[0]);
            return 1;
        }

        std::vector<std::string> traceNames;
        for (const DirectoryEntry &entry : fs::ls(opts.testPath))
            if (entry.type == FILE_REGULAR && entry.name.ends_with(".json"))
                traceNames.push_back(entry.name);
        std::ranges::sort(traceNames);

        for (PathView traceName : traceNames) {
            testing::RegisterTest("Retrace", traceName.withExtension("").str().c_str(),
                                  nullptr, nullptr, __FILE__, __LINE__,
                                  [tracePath = opts.testPath / traceName] { return new RetraceTest(tracePath); });
        }

        testing::InitGoogleTest(&argc, argv);
        if (opts.listRequested)
            return RUN_ALL_TESTS();

        GoogleTestCleanupWaiter waiter; // Outlives the control thread, which `starter` joins.
        GameStarter starter(opts);
        int exitCode = 0;
        starter.runInstrumented([&] (EngineController *game) {
            waiter.watchCurrentThread();
            RetraceTest::init(game, starter.application());
            exitCode = RUN_ALL_TESTS();
        });
        return exitCode;
    } catch (const std::exception &e) {
        fmt::print(stderr, "{}\n", e.what());
        return 1;
    }
}
