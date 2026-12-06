#include <string>
#include <string_view>

#include "Utility/Memory/Blob.h"
#include "Utility/Streams/FileOutputStream.h"
#include "Utility/System/Fs.h"

#include "IntegrationTest.h"

constexpr std::string_view configName = "openenroth.ini";

TEST_F(IntegrationTest, Issue1167a) {
    // Startup looked for openenroth.ini in the wrong place, a first start has to create it in the user folder.
    ProcessResult result = runOpenEnroth({"--headless", "--exit-after-start", "--user-path", userPath().str()});
    EXPECT_EQ(result.exitCode, 0) << result.stdErr;
    EXPECT_TRUE(fs::exists(userPath() / configName)) << result.stdErr;
}

TEST_F(IntegrationTest, Issue1167b) {
    // The game ignored openenroth.ini on startup, ran with the defaults and wrote them over the file on exit.
    FileOutputStream(userPath() / configName).write("[gameplay]\nparty_walk_speed = 400\n");

    ProcessResult result = runOpenEnroth({"--headless", "--exit-after-start", "--user-path", userPath().str()});
    EXPECT_EQ(result.exitCode, 0) << result.stdErr;
    EXPECT_TRUE(Blob::fromFile(userPath() / configName).str().contains("party_walk_speed = 400")) << result.stdErr;
}

TEST_F(IntegrationTest, Pr2683a) {
    // A run should leave a crash log in the user folder with a started line and a clean exit line.
    ProcessResult result = runOpenEnroth({"--headless", "--exit-after-start", "--user-path", userPath().str()});
    EXPECT_EQ(result.exitCode, 0) << result.stdErr;
    ASSERT_TRUE(fs::exists(userPath() / "crash.log")) << result.stdErr;

    std::string log(Blob::fromFile(userPath() / "crash.log").str());
    EXPECT_TRUE(log.starts_with("--- started ")) << log;
    EXPECT_TRUE(log.contains("\n--- clean exit ")) << log;
}

TEST_F(IntegrationTest, Pr2683b) {
    // A headless run that fails at startup should exit with an error rather than wait for a key.
    ProcessResult result = runOpenEnroth({"--headless", "--exit-after-start", "--data-path", userPath().str(),
                                          "--user-path", userPath().str()});
    EXPECT_FALSE(result.timedOut) << result.stdErr;
    EXPECT_EQ(result.exitCode, 1) << result.stdErr;
}
