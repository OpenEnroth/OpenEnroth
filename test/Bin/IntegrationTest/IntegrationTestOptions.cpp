#include "IntegrationTestOptions.h"

#include <memory>
#include <string>

#include "Testing/Extensions/GoogleTestHelp.h"

#include "Library/Cli/CliApp.h"

IntegrationTestOptions IntegrationTestOptions::parse(int argc, char **argv) {
    IntegrationTestOptions result;

    std::unique_ptr<CliApp> app = std::make_unique<CliApp>();

    std::string requiredOptions = "Required Options";
    std::string otherOptions = "Other Options";

    auto binaryPathOption = app->add_option("--binary-path", result.binaryPath,
                                            "Path to the OpenEnroth binary to test.")->check(CLI::ExistingFile)->required()->option_text("PATH")->group(requiredOptions);
    addGoogleTestHelpFlag(app.get())->group(otherOptions);
    app->add_flag_callback(
        "--gtest_list_tests", [&] { binaryPathOption->required(false); },
        "List the names of all tests instead of running them.")->group(""); // group("") hides the option. It's shown in gtest's help.
    app->allow_extras();

    app->parse(argc, argv, &result.exitRequested);

    return result;
}
