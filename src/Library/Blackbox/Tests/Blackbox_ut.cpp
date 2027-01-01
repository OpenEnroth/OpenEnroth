#include <cstdlib>
#include <exception>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/Blackbox/Blackbox.h"
#include "Library/StackTrace/StackTraceOnCrash.h"

#include "Utility/Attributes.h"
#include "Utility/Memory/Blob.h"
#include "Utility/Streams/FileOutputStream.h"
#include "Utility/String/Split.h"
#include "Utility/System/Fs.h"

static const Path logPath("blackbox_ut.log"); // Relative, a death test child runs in the same directory.
static const Path oldLogPath("blackbox_ut.log.old");

class BlackboxTest : public testing::Test {
    // Every test runs the blackbox in a death test child. It registers a process-wide callback and holds its
    // file open for good, so the parent never constructs one. A second instance asserts, and on windows the
    // parent couldn't remove the file afterwards.
 protected:
    std::vector<std::string> logLines() {
        std::vector<std::string> result;
        Blob log = Blob::fromFile(logPath);
        for (std::string_view line : split(log.str()).by('\n'))
            if (!line.empty())
                result.emplace_back(line);
        return result;
    }

 private:
    ScopedTestFileSlot _logSlot{logPath};
    ScopedTestFileSlot _oldLogSlot{oldLogPath};
};

UNIT_TEST_FIXTURE(BlackboxTest, StartedAndCleanExitLinesAreWritten) {
    // A blackbox should write a started line when it's constructed and a clean exit line when it's destroyed.
    EXPECT_EXIT({
        bool logging = false;
        {
            Blackbox blackbox(logPath, &printCrashChunk);
            logging = blackbox.isLogging();
        }
        std::exit(logging ? 0 : 1);
    }, testing::ExitedWithCode(0), "");

    std::vector<std::string> lines = logLines();
    ASSERT_EQ(lines.size(), 2);
    EXPECT_TRUE(lines[0].starts_with("--- started "));
    EXPECT_CONTAINS(lines[0], "pid=");
    EXPECT_TRUE(lines[1].starts_with("--- clean exit "));
}

UNIT_TEST_FIXTURE(BlackboxTest, ExitDuringUnwindingIsNotClean) {
    // A blackbox destroyed during unwinding should log an exit with an exception.
    EXPECT_EXIT({
        try {
            Blackbox blackbox(logPath, &printCrashChunk);
            throw std::runtime_error("unwinding");
        } catch (const std::exception &) {
        }
        std::exit(0);
    }, testing::ExitedWithCode(0), "");

    std::vector<std::string> lines = logLines();
    ASSERT_EQ(lines.size(), 2);
    EXPECT_TRUE(lines[1].starts_with("--- exiting with exception "));
}

UNIT_TEST_FIXTURE(BlackboxTest, OversizedLogIsRotated) {
    // A log should be rotated to .old once it has grown past a megabyte, and kept as it is up to that.
    for (auto [size, rotated] : {std::pair(1024 * 1024, false), std::pair(1024 * 1024 + 1, true)}) {
        FileOutputStream(logPath).write(std::string(size, 'x'));

        EXPECT_EXIT({
            {
                Blackbox blackbox(logPath, &printCrashChunk);
            }
            std::exit(0);
        }, testing::ExitedWithCode(0), "");

        EXPECT_EQ(fs::stat(oldLogPath), rotated ? FileStat(FILE_REGULAR, size) : FileStat());
        EXPECT_EQ(Blob::fromFile(logPath).str().starts_with("--- started "), rotated);
    }
}

#ifndef __ANDROID__ // No crash handlers on android.

MM_NOINLINE int blackboxCrashingFunction() {
    // Faults at a small address rather than at zero, so that the code differs from the null write in the stack
    // trace tests - the windows linker folds identical functions into one, and the trace then names whichever
    // survived.
    int *volatile nowhere = reinterpret_cast<int *>(64); // Volatile, or the store is folded away.
    *nowhere = 1;
    return *nowhere; // The read feeds the return value, a store on its own is dead code that some compilers drop.
}

UNIT_TEST_FIXTURE(BlackboxTest, CrashIsInTheFileBeforeTheChainedCallbackRuns) {
    // The crash log should hold the trace by the time the chained callback gets the final chunk. The callback
    // below checks the file at exactly that moment and reports on stderr, which is what the death test sees.
    EXPECT_DEATH({
        GTEST_FLAG_SET(catch_exceptions, false);

        Blackbox blackbox(logPath, [](std::string_view text, bool final) {
            printCrashChunk(text, final);
            if (final)
                printCrashChunk(Blob::fromFile(logPath).str().contains("blackboxCrashingFunction") ? "trace was in the file" : "trace was not in the file", false);
        });
        blackboxCrashingFunction();
    }, testing::AllOf(testing::HasSubstr("Crashed because of"), testing::HasSubstr("trace was in the file")));

    std::string log(Blob::fromFile(logPath).str());
    EXPECT_CONTAINS(log, "--- started ");
    EXPECT_CONTAINS(log, "Crashed because of");
    EXPECT_CONTAINS(log, "blackboxCrashingFunction");
    EXPECT_MISSES(log, "--- clean exit");
    EXPECT_MISSES(log, "--- exiting with exception");
}

UNIT_TEST_FIXTURE(BlackboxTest, UnopenableLogLeavesTheCrashToTheChainedCallback) {
    // A blackbox that can't open its log should say so, and still hand a crash on to the chained callback.
    FileOutputStream(logPath).write(""); // A file where the log's folder should be.

    EXPECT_DEATH({
        GTEST_FLAG_SET(catch_exceptions, false);

        Blackbox blackbox(logPath / "crash.log", [](std::string_view text, bool final) {
            printCrashChunk(text, final);
            if (final)
                printCrashChunk("chained callback ran", false);
        });
        if (!blackbox.isLogging())
            printCrashChunk("not logging", false);
        blackboxCrashingFunction();
    }, testing::AllOf(testing::HasSubstr("not logging"), testing::HasSubstr("blackboxCrashingFunction"),
                      testing::HasSubstr("chained callback ran")));
}

#endif // !__ANDROID__
