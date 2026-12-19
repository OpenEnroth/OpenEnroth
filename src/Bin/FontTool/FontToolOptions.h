#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "Library/Font/Shadow.h"

#include "Utility/String/Encoding.h"
#include "Utility/System/Path.h"

#include "Render.h"
#include "Search.h"

inline constexpr std::string_view FONT_EXTENSIONS[] = { // What `search` looks for in directories.
    ".ttf", ".otf", ".ttc", ".otc", ".tt", ".pfb", ".pfa", ".dfont", ".woff"
};

struct FontToolOptions {
    enum class Subcommand {
        SUBCOMMAND_CONVERT,
        SUBCOMMAND_MERGE,
        SUBCOMMAND_RENDER,
        SUBCOMMAND_DIFF,
        SUBCOMMAND_SEARCH,
    };
    using enum Subcommand;

    Subcommand subcommand = SUBCOMMAND_CONVERT;
    bool helpPrinted = false;

    TextEncoding encoding = ENCODING_WINDOWS_1252; // Encoding of LOD font inputs.
    Path input;
    Path secondInput; // Second font for diff.
    std::vector<Path> inputs; // Fonts to merge, or candidate fonts and directories for search.
    Path output;
    std::string text; // UTF-8, empty means the default for the subcommand.
    std::optional<ShadowMode> shadow; // Unset leaves the shadows as they are.

    int faceIndex = 0;
    RenderSettings render;

    int scale = 4;

    std::vector<Path> references;
    Path listPath; // File listing candidate fonts and directories, one path per line.
    SearchOptions search;

    static FontToolOptions parse(int argc, char **argv);
};
