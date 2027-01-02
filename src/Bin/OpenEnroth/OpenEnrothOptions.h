#pragma once

#include <string>
#include <vector>

#include "Application/Startup/GameStarterOptions.h"

#include "Utility/System/Path.h"

class GameConfig;
class Platform;

struct OpenEnrothOptions : public GameStarterOptions {
    enum class Subcommand {
        SUBCOMMAND_GAME,
        SUBCOMMAND_PLAY,
        SUBCOMMAND_RETRACE
    };
    using enum Subcommand;

    struct RetraceOptions {
        std::vector<Path> traces;
    };

    struct PlayOptions {
        std::vector<Path> traces;
        float speed = 1.0f;
    };

    Subcommand subcommand = SUBCOMMAND_GAME;
    bool exitRequested = false; // True means that a flag like --help has done its job, and the program should exit.
    RetraceOptions retrace;
    PlayOptions play;

    /**
     * Parses OpenEnroth command line options.
     *
     * @param argc                      argc as passed to main.
     * @param argv                      argv as passed to main.
     * @throw std::exception            On errors.
     */
    static OpenEnrothOptions parse(int argc, char **argv);
};
