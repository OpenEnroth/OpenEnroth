#include "CliApp.h"

void CliApp::parse(int argc, const char *const *argv, bool *exitRequested) {
    if (get_help_ptr()) { // Null if the app has a --help flag of its own.
        // Options are listed in the order they were added, so this places --help last.
        set_help_flag("-h,--help", "Print help and exit.");
        for (CLI::App *subcommand : get_subcommands({})) // An empty filter returns all subcommands.
            subcommand->set_help_flag("-h,--help", "Print help and exit.");
    }

    // Note: we don't call base_type::ensure_utf8 here, it's the caller's responsibility.
    try {
        base_type::parse(argc, argv);
    } catch (const CLI::Success &e) { // Includes CLI::CallForHelp and the like.
        base_type::exit(e);
        *exitRequested = true;
    }
    // Other exceptions are propagated.
}
