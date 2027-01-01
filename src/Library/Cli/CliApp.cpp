#include "CliApp.h"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

/**
 * Lists `--help` last in its group, no matter when it was added.
 */
class HelpLastFormatter : public CLI::Formatter {
 public:
    virtual std::string make_group(std::string group, bool isPositional, std::vector<const CLI::Option *> options) const override {
        std::ranges::stable_sort(options, {}, [](const CLI::Option *option) { return option->check_lname("help"); });
        return CLI::Formatter::make_group(std::move(group), isPositional, std::move(options));
    }
};

CliApp::CliApp(std::string description) : base_type(std::move(description)) {
    // Subcommands inherit both.
    set_help_flag("-h,--help", "Print help and exit.");
    formatter(std::make_shared<HelpLastFormatter>());
}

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
