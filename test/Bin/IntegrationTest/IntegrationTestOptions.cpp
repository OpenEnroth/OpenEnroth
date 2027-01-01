#include "IntegrationTestOptions.h"

#include <memory>
#include <optional>
#include <string>

#include "Core/Licenses/Licenses.h"

#include "Testing/Extensions/GoogleTestHelp.h"

#include "Library/Cli/CliApp.h"

IntegrationTestOptions IntegrationTestOptions::parse(int argc, char **argv) {
    IntegrationTestOptions result;
    std::optional<std::string> binaryPath;

    std::unique_ptr<CliApp> app = std::make_unique<CliApp>();

    std::string requiredOptions = "Required Options";
    std::string otherOptions = "Other Options";

    auto binaryPathOption = app->add_option("--binary-path", binaryPath,
                                            "Path to the OpenEnroth binary to test.")->check(CLI::ExistingFile)->option_text("PATH")->group(requiredOptions);
    addLicenseFlag(app.get())->group(otherOptions);
    addGoogleTestHelpFlag(app.get())->group(otherOptions);
    app->add_flag(
        "--gtest_list_tests", result.listRequested,
        "List the names of all tests instead of running them.")->group(""); // group("") hides the option. It's shown in gtest's help.
    app->allow_extras();

    app->parse(argc, argv, &result.exitRequested);

    if (!result.listRequested && !result.exitRequested && !binaryPath)
        throw CLI::RequiredError(binaryPathOption->get_name());
    result.binaryPath = Path(binaryPath.value_or(""));

    return result;
}
