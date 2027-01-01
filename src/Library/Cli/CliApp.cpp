#include "CliApp.h"

void CliApp::parse(int argc, const char *const *argv, bool *exitRequested) {
    // Note: we don't call base_type::ensure_utf8 here, it's the caller's responsibility.
    try {
        base_type::parse(argc, argv);
    } catch (const CLI::Success &e) { // Includes CLI::CallForHelp and the like.
        base_type::exit(e);
        *exitRequested = true;
    }
    // Other exceptions are propagated.
}
