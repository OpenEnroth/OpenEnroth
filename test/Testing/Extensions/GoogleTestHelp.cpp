#include "GoogleTestHelp.h"

#include <gtest/gtest.h>

#include <string>

#include "Utility/String/Format.h"

void addGoogleTestHelpFlag(CliApp *app, const std::string &group) {
    app->set_help_flag(); // Removes the default flag.
    app->add_flag_callback(
        "-h,--help",
        [app] {
            fmt::print("{}\n", app->help());

            int argc = 2;
            std::string name = app->get_name();
            char help[] = "--help";
            char *argv[] = { name.data(), help, nullptr };
            testing::InitGoogleTest(&argc, argv);
            throw CLI::Success();
        },
        "Print help and exit.")->group(group);
}
