#include "GameTestOptions.h"

#include <memory>
#include <string>

#include "Testing/Extensions/GoogleTestHelp.h"

#include "Library/Cli/CliApp.h"

GameTestOptions GameTestOptions::parse(int argc, char **argv) {
    GameTestOptions result;
    result.ramFsUserData = true; // We want reproducible tests, so shouldn't depend on external user data.
    result.quickStart = true;

    std::unique_ptr<CliApp> app = std::make_unique<CliApp>();

    std::string requiredOptions = "Required Options";
    std::string otherOptions = "Other Options";

    auto testPathOption = app->add_option("--test-path", result.testPath,
                                          "Path to test data dir.")->check(CLI::ExistingDirectory)->option_text("PATH")->group(requiredOptions)->required();
    app->add_option(
        "--data-path", result.dataPath,
        "Path to game data dir.")->check(CLI::ExistingDirectory)->option_text("PATH")->group(otherOptions);
    app->add_flag(
        "--headless", result.headless,
        "Run in headless mode.")->group(otherOptions);
    app->add_option(
        "--speed", result.speed,
        "Playback speed, default is infinite, use '1.0' for realtime playback.")->option_text("SPEED")->group(otherOptions);
    app->add_flag(
        "--tracing-rng", result.tracingRng,
        "Use random number generators that print stack trace on each call.")->group(otherOptions);
    app->add_option(
        "--log-level", result.logLevel,
        "Log level, one of 'none', 'trace', 'debug', 'info', 'warning', 'error', 'critical'.")->option_text("LOG_LEVEL")->group(otherOptions);
    app->add_flag_callback(
        "-v,--verbose", [&] { result.logLevel = LOG_TRACE; },
        "Set log level to 'trace'.")->group(otherOptions);
    addGoogleTestHelpFlag(app.get())->group(otherOptions);
    app->add_flag_callback(
        "--gtest_list_tests", [&] { testPathOption->required(false); },
        "List the names of all tests instead of running them.")->group(""); // group("") hides the option. It's shown in gtest's help.
    app->allow_extras();

    app->parse(argc, argv, &result.exitRequested);

    return result;
}
