#include "FontToolOptions.h"

#include <map>
#include <memory>
#include <string>

#include "Library/Cli/CliApp.h"

#include "Utility/String/Format.h"


FontToolOptions FontToolOptions::parse(int argc, char **argv) {
    FontToolOptions result;
    std::unique_ptr<CliApp> app = std::make_unique<CliApp>(
        "Bitmap font tool. Reads LOD fonts (.fnt) and BDF fonts (.bdf), renders outline and bitmap fonts with\n"
        "FreeType, and searches font collections for the typeface a bitmap font was rendered from.\n"
        "\n"
        "Paths to LOD and BDF fonts can point into archives, as in 'data/icons.lod/arrus.fnt'.\n");

    app->set_help_flag("-h,--help", "Print help and exit.");
    app->require_subcommand();

    std::map<std::string, TextEncoding> encodings = {
        {"ascii", ENCODING_ASCII},
        {"latin1", ENCODING_ISO_8859_1},
        {"cp1251", ENCODING_WINDOWS_1251},
        {"cp1252", ENCODING_WINDOWS_1252},
    };
    auto addEncoding = [&](CLI::App *command) {
        command->add_option("--encoding", result.encoding, "Encoding of every LOD font input, cp1252 by default. Use cp1251 for Russian fonts.")
            ->transform(CLI::CheckedTransformer(encodings))->option_text("ENC");
    };
    auto addText = [&](CLI::App *command, std::string_view description) {
        command->add_option("--text", result.text, std::string(description))->option_text("STR");
    };
    std::map<std::string, ShadowMode> shadows = {
        {"none", SHADOW_NONE},
        {"drop", SHADOW_DROP},
        {"outline", SHADOW_OUTLINE},
        {"only", SHADOW_ONLY},
    };
    auto addShadow = [&](CLI::App *command, const std::map<std::string, ShadowMode> &modes, std::string_view description) {
        command->add_option("--shadow", result.shadow, std::string(description))
            ->transform(CLI::CheckedTransformer(modes))->option_text("MODE");
    };
    std::string shadowModes = "none, drop, outline, or only to draw the text in the shadow color. Only for .png output, BDF fonts "
                              "store only the text.";
    std::string shadowHelp = "Redraw the shadow: " + shadowModes;

    CLI::App *convert = app->add_subcommand("convert", "Convert a font to .bdf, or render its glyphs into a .png sheet.",
                                            result.subcommand, SUBCOMMAND_CONVERT)->fallthrough();
    addEncoding(convert);
    addShadow(convert, shadows, shadowHelp);
    convert->add_option("INPUT", result.input, "LOD or BDF font to convert.")->required()->option_text(" ");
    convert->add_option("OUTPUT", result.output, "Output path, .bdf or .png.")->required()->option_text(" ");

    CLI::App *merge = app->add_subcommand("merge",
                                          "Merge fonts of the same height, a later font's glyph replaces an earlier one's. Glyphs are copied as they are, "
                                          "without lining up the baselines. Options go before the fonts.",
                                          result.subcommand, SUBCOMMAND_MERGE)->fallthrough();
    addEncoding(merge);
    addShadow(merge, shadows, shadowHelp);
    merge->positionals_at_end(); // Lets the last argument go to OUTPUT after INPUTS takes the rest.
    merge->add_option("INPUTS", result.inputs, "LOD or BDF fonts to merge.")->required()->option_text(" ");
    merge->add_option("OUTPUT", result.output, "Output path, .bdf or .png.")->required()->option_text(" ");

    CLI::App *render = app->add_subcommand("render", "Render an outline or bitmap font into a bitmap font.",
                                           result.subcommand, SUBCOMMAND_RENDER)->fallthrough();
    render->add_option("--face-index", result.faceIndex, "Face to render, for font collections.")->check(CLI::NonNegativeNumber)->option_text("N");
    render->add_option("--ppem", result.render.ppem, "Pixels per em. For a bitmap font, its height in pixels.")->required()->check(CLI::PositiveNumber)->option_text("N");
    CLI::Option *gray = render->add_flag_callback("--gray", [&] { result.render.mode = RASTER_GRAY; },
                                                  "Render outlines anti-aliased and threshold the result, instead of rendering in mono. Thresholds the levels of a gray bitmap font.");
    render->add_option("--threshold", result.render.threshold, "Coverage threshold for --gray, 1-255, 128 by default.")->check(CLI::Range(1, 255))->needs(gray)->option_text("N");
    render->add_flag("--bold", result.render.bold, "Embolden the way GDI does, by drawing every glyph again a pixel to the right.");
    render->add_flag("--oblique", result.render.oblique, "Slant the outlines the way FreeType and GDI simulate italics. Outline fonts only.");
    render->add_option("--baseline", result.render.baseline, "Row of the baseline in the glyph cell.")->required()->option_text("N");
    render->add_option("--height", result.render.height, "Height of the glyph cell.")->required()->check(CLI::PositiveNumber)->option_text("N");
    render->add_option("--ink-offset", result.render.inkOffset, "Move every glyph right by this many pixels, keeping the advance.")->option_text("N");
    render->add_option("--extra-advance", result.render.extraAdvance, "Add this many pixels to every glyph's advance.")->option_text("N");
    addShadow(render, shadows, "Shadow to draw: " + shadowModes);
    addText(render, "Characters to render. Defaults to every character cp1252 and cp1251 have, which is what the game's fonts can hold.");
    render->add_option("FONT", result.input, "Font file to render.")->required()->option_text(" ");
    render->add_option("OUTPUT", result.output, "Output path, .bdf or .png.")->required()->option_text(" ");

    CLI::App *diff = app->add_subcommand(
        "diff",
        "Draw two fonts glyph by glyph into a .png. The rows are the first font's glyphs, the second font's glyphs, and\n"
        "an overlay of their text, white where both fonts have it, red where only the first one does, and cyan where\n"
        "only the second one does. Below them the characters are set in a line in each font.",
        result.subcommand, SUBCOMMAND_DIFF)->fallthrough();
    addEncoding(diff);
    addText(diff, "Characters to draw. Defaults to every character either font has.");
    std::map<std::string, ShadowMode> diffShadows = shadows;
    diffShadows.erase("only"); // The overlay compares the text, and `only` leaves none.
    addShadow(diff, diffShadows, "Redraw both fonts' shadows: none, drop or outline.");
    diff->add_option("--scale", result.scale, "Upscaling factor, 4 by default.")->check(CLI::PositiveNumber)->option_text("N");
    diff->add_option("A", result.input, "First LOD or BDF font.")->required()->option_text(" ");
    diff->add_option("B", result.secondInput, "Second LOD or BDF font.")->required()->option_text(" ");
    diff->add_option("OUTPUT", result.output, "Output .png path.")->required()->option_text(" ");

    CLI::App *search = app->add_subcommand(
        "search",
        "Find the outline or bitmap fonts that render into the reference fonts. Distances are the number of pixels\n"
        "that differ. A real match scores near zero, and a font that doesn't match scores in the hundreds or more. The\n"
        "ink pixels printed for each reference are the distance a blank render would score. Each match also lists how\n"
        "many glyphs have exactly the reference's ink width, and how many are spaced exactly as the match's\n"
        "--ink-offset and --extra-advance say. The render options printed for a match leave those two out when they're 0.",
        result.subcommand, SUBCOMMAND_SEARCH)->fallthrough();
    addEncoding(search);
    addText(search, "Characters to match on. Defaults to every printable ASCII character and Russian letter a reference has.");
    search->add_option("--reference", result.references, "LOD or BDF font to search for, can be repeated.")->allow_extra_args(false)->required()->option_text("FONT");
    search->add_option("--list", result.listPath, "File listing candidate fonts and directories, one path per line, relative to the current directory.")->check(CLI::ExistingFile)->option_text("FILE");
    search->add_option("--top", result.search.top, "Number of matches to print per reference, 20 by default.")->check(CLI::PositiveNumber)->option_text("N");
    CLI::Option *ppemWindow = search->add_option("--ppem-window", result.search.ppemWindow, "Sizes to try on either side of the estimated one, 2 by default.")
        ->check(CLI::NonNegativeNumber)->option_text("N");
    search->add_flag("--exhaustive", result.search.exhaustive,
                     fmt::format("Try every size of at least {} pixels per em within {} pixels of the reference's height and every baseline "
                                 "instead of estimating them, and place glyphs up to {} pixels left and right of their estimated spots instead "
                                 "of 1. Slow, for checking the estimates.", MIN_PPEM, EXHAUSTIVE_PPEM_RANGE, EXHAUSTIVE_MAX_OFFSET))
        ->excludes(ppemWindow);
    search->add_flag("--oblique", result.search.oblique, "Also try slanted renders of outline fonts, the way FreeType and GDI simulate italics. Doubles the search time.");
    search->add_option("--threads", result.search.threads, "Number of threads, one per core by default.")->check(CLI::PositiveNumber)->option_text("N");
    search->add_option("FONTS", result.inputs, fmt::format("Candidate font files, and directories to search recursively for {} files.",
                                                           fmt::join(FONT_EXTENSIONS, ", ")))->option_text(" ");

    app->parse(argc, argv, result.helpPrinted);
    return result;
}
