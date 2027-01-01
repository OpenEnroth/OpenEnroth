#pragma once

#include <utility>
#include <string>

#include <CLI/CLI.hpp>

/**
 * A thin wrapper around `CLI:App` that simplifies the code for our use cases. The app and its subcommands have a
 * `-h,--help` flag, which is always listed last in its group.
 */
class CliApp : public CLI::App {
    using base_type = CLI::App;
 public:
    /**
     * @param description               Text to print at the top of the help.
     */
    explicit CliApp(std::string description = {});

    template<class SubcommandEnum>
    CLI::App *add_subcommand(std::string name, std::string description, SubcommandEnum &target, SubcommandEnum targetValue) {
        auto callback = [target = &target, targetValue] {
            *target = targetValue;
        };
        return base_type::add_subcommand(std::move(name), std::move(description))->callback(std::move(callback));
    }

    /**
     * @param argc                      Number of arguments.
     * @param argv                      Arguments, the first one is the name of the executable.
     * @param[out] exitRequested        Set to `true` if a flag like `--help` has done its job and the program should
     *                                  exit. Callbacks of other flags can ask for the same by throwing `CLI::Success`.
     */
    void parse(int argc, const char *const *argv, bool *exitRequested);
};
