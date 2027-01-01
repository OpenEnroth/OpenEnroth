#pragma once

#include "Application/Startup/GameStarterOptions.h"

struct CodeGenOptions : GameStarterOptions {
    enum class Subcommand {
        SUBCOMMAND_NONE,
        SUBCOMMAND_ITEM_ID,
        SUBCOMMAND_MAP_ID,
        SUBCOMMAND_BEACON_MAPPING,
        SUBCOMMAND_HOUSE_ID,
        SUBCOMMAND_MONSTER_ID,
        SUBCOMMAND_MONSTER_TYPE,
        SUBCOMMAND_BOUNTY_HUNT,
        SUBCOMMAND_MUSIC,
        SUBCOMMAND_DECORATIONS,
        SUBCOMMAND_SPEECH_PORTRAITS,
        SUBCOMMAND_LSTR_ID,
    };
    using enum Subcommand;

    Subcommand subcommand = SUBCOMMAND_NONE;
    bool exitRequested = false; // True means that a flag like --help has done its job, and the program should exit.

    static CodeGenOptions parse(int argc, char **argv);
};
