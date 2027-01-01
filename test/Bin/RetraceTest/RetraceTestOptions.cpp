#include "RetraceTestOptions.h"

#include <memory>
#include <string>

#include "Testing/Extensions/GoogleTestHelp.h"

#include "Library/Cli/CliApp.h"

RetraceTestOptions RetraceTestOptions::parse(int argc, char **argv) {
    RetraceTestOptions result;
    result.ramFsUserData = true; // We want reproducible tests, so shouldn't depend on external user data.
    result.quickStart = true;

    std::unique_ptr<CliApp> app = std::make_unique<CliApp>();

    std::string requiredOptions = "Required Options";
    std::string otherOptions = "Other Options";

    app->add_option(
        "--test-path", result.testPath,
        "Path to test data dir.")->check(CLI::ExistingDirectory)->required()->option_text("PATH")->group(requiredOptions);
    app->add_option(
        "--data-path", result.dataPath,
        "Path to game data dir.")->check(CLI::ExistingDirectory)->option_text("PATH")->group(otherOptions);
    app->add_flag(
        "--headless", result.headless,
        "Run in headless mode.")->group(otherOptions);
    app->add_option(
        "--log-level", result.logLevel,
        "Log level, one of 'none', 'trace', 'debug', 'info', 'warning', 'error', 'critical'.")->option_text("LOG_LEVEL")->group(otherOptions);
    app->add_flag_callback(
        "-v,--verbose", [&] { result.logLevel = LOG_TRACE; },
        "Set log level to 'trace'.")->group(otherOptions);
    addGoogleTestHelpFlag(app.get())->group(otherOptions);
    app->allow_extras();

    app->parse(argc, argv, &result.exitRequested);

    return result;
}
