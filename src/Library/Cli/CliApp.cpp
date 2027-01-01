#include "CliApp.h"

void CliApp::parse(int argc, const char *const *argv, bool *exitRequested) {
    // Options are listed in the order they were added, so --help is added last.
    if (!get_option_no_throw("--help"))
        set_help_flag("-h,--help", "Print help and exit.");
    for (CLI::App *subcommand : get_subcommands({})) // An empty filter returns all subcommands.
        if (!subcommand->get_option_no_throw("--help"))
            subcommand->set_help_flag("-h,--help", "Print help and exit.");

    // Note: we don't call base_type::ensure_utf8 here, it's the caller's responsibility.
    try {
        base_type::parse(argc, argv);
    } catch (const CLI::Success &e) { // Includes CLI::CallForHelp and the like.
        base_type::exit(e); // Prints the help for CLI::CallForHelp, doesn't exit the program.
        *exitRequested = true;
    }
    // Other exceptions are propagated.
}
