#include "GoogleTestHelp.h"

#include <gtest/gtest.h>

#include <string>

#include "Utility/String/Format.h"

CLI::Option *addGoogleTestHelpFlag(CliApp *app) {
    app->set_help_flag(); // Removes the flag that CLI11 adds by default.
    return app->add_flag_callback(
        "-h,--help", [app] {
            fmt::print("{}\n", app->help());

            int argc = 2;
            std::string name = app->get_name();
            char help[] = "--help";
            char *argv[] = { name.data(), help, nullptr };
            testing::InitGoogleTest(&argc, argv);
            throw CLI::Success();
        },
        "Print help and exit.");
}
