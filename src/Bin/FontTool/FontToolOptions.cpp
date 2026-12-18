#include "FontToolOptions.h"

#include <map>
#include <memory>
#include <string>

#include "Library/Cli/CliApp.h"

FontToolOptions FontToolOptions::parse(int argc, char **argv) {
    FontToolOptions result;
    std::unique_ptr<CliApp> app = std::make_unique<CliApp>(
        "Bitmap font tool. Reads LOD fonts (.fnt) and BDF fonts (.bdf), renders outline fonts with FreeType,\n"
        "and searches font collections for the typeface a bitmap font was rendered from.\n"
        "\n"
        "Font paths can point into archives, as in 'data/icons.lod/arrus.fnt'.\n");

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
    auto addShadow = [&](CLI::App *command, std::string_view description) {
        command->add_option("--shadow", result.shadow, std::string(description))
            ->transform(CLI::CheckedTransformer(std::map<std::string, ShadowMode>{
                {"none", SHADOW_NONE}, {"drop", SHADOW_DROP}, {"outline", SHADOW_OUTLINE}, {"only", SHADOW_ONLY}}))->option_text("MODE");
    };

    CLI::App *convert = app->add_subcommand("convert", "Convert a font to .bdf, or render its glyphs into a .png sheet.",
                                            result.subcommand, SUBCOMMAND_CONVERT)->fallthrough();
    addEncoding(convert);
    addShadow(convert, "Redraw the shadow: none, drop, outline, or only to draw the text in the shadow color. Only for .png output, BDF fonts store only the text.");
    convert->add_option("INPUT", result.input, "Font to convert.")->required()->option_text(" ");
    convert->add_option("OUTPUT", result.output, "Output path, .bdf or .png.")->required()->option_text(" ");

    CLI::App *merge = app->add_subcommand("merge", "Merge fonts of the same height, the first font that has a glyph wins. Glyphs are copied as they are, without lining up the baselines.",
                                          result.subcommand, SUBCOMMAND_MERGE)->fallthrough();
    addEncoding(merge);
    merge->positionals_at_end(); // Lets the last argument go to OUTPUT after INPUTS takes the rest.
    merge->add_option("INPUTS", result.inputs, "Fonts to merge.")->required()->option_text(" ");
    merge->add_option("OUTPUT", result.output, "Output path, .bdf or .png.")->required()->option_text(" ");

    CLI::App *render = app->add_subcommand("render", "Render an outline or bitmap font into a bitmap font.",
                                           result.subcommand, SUBCOMMAND_RENDER)->fallthrough();
    render->add_option("--face-index", result.faceIndex, "Face to render, for font collections.")->check(CLI::NonNegativeNumber)->option_text("N");
    render->add_option("--ppem", result.render.ppem, "Pixels per em. For a bitmap font, its height in pixels.")->required()->check(CLI::PositiveNumber)->option_text("N");
    CLI::Option *gray = render->add_flag("--gray", result.gray, "Render outlines anti-aliased and threshold the result, instead of rendering in mono. Thresholds the levels of a gray bitmap font.");
    render->add_option("--threshold", result.render.threshold, "Coverage threshold for --gray, 1-255, 128 by default.")->check(CLI::Range(1, 255))->needs(gray)->option_text("N");
    render->add_flag("--bold", result.render.bold, "Embolden the way GDI does, by drawing every glyph again a pixel to the right.");
    render->add_flag("--oblique", result.render.oblique, "Slant the outlines the way FreeType and GDI simulate italics. Outline fonts only.");
    render->add_option("--baseline", result.render.baseline, "Row of the baseline in the glyph cell.")->required()->option_text("N");
    render->add_option("--height", result.render.height, "Height of the glyph cell.")->required()->check(CLI::PositiveNumber)->option_text("N");
    render->add_option("--ink-offset", result.render.inkOffset, "Move every glyph right by this many pixels, keeping the advance.")->option_text("N");
    render->add_option("--extra-advance", result.render.extraAdvance, "Add this many pixels to every glyph's advance.")->option_text("N");
    addShadow(render, "Shadow to draw: none, drop, outline, or only to draw the text in the shadow color. Only for .png output, BDF fonts store only the text.");
    addText(render, "Characters to render. Defaults to every character windows-1252 and windows-1251 have, which is what the game's fonts can hold.");
    render->add_option("FONT", result.input, "Font file to render.")->required()->option_text(" ");
    render->add_option("OUTPUT", result.output, "Output path, .bdf or .png.")->required()->option_text(" ");

    CLI::App *diff = app->add_subcommand(
        "diff",
        "Draw two fonts glyph by glyph into a .png. The rows are the first font's glyphs, the second font's glyphs, and\n"
        "an overlay of their text, white where both fonts have it, red where only the first one does, and cyan where\n"
        "only the second one does. Below them the characters are set as text in each font.",
        result.subcommand, SUBCOMMAND_DIFF)->fallthrough();
    addEncoding(diff);
    addText(diff, "Characters to draw. Defaults to every character either font has.");
    addShadow(diff, "Redraw both fonts' shadows: none, drop, outline, or only to draw the text in the shadow color.");
    diff->add_option("--scale", result.scale, "Upscaling factor, 4 by default.")->check(CLI::PositiveNumber)->option_text("N");
    diff->add_option("A", result.input, "First font.")->required()->option_text(" ");
    diff->add_option("B", result.secondInput, "Second font.")->required()->option_text(" ");
    diff->add_option("OUTPUT", result.output, "Output .png path.")->required()->option_text(" ");

    CLI::App *search = app->add_subcommand(
        "search",
        "Find the outline or bitmap fonts that render into the reference fonts. Distances are the number of pixels\n"
        "that differ. A real match scores near zero, and a font that doesn't match scores in the hundreds or more. The\n"
        "ink pixels printed for each reference are the distance a blank render would score. Each match also lists how\n"
        "many glyphs have exactly the reference's ink width, and how many are spaced exactly as the match's\n"
        "--ink-offset and --extra-advance say, 0 when they aren't printed.",
        result.subcommand, SUBCOMMAND_SEARCH)->fallthrough();
    addEncoding(search);
    addText(search, "Characters to match on. Defaults to every printable ASCII and Cyrillic glyph a reference has.");
    search->add_option("--reference", result.references, "Bitmap font to search for, can be repeated.")->allow_extra_args(false)->required()->option_text("FONT");
    search->add_option("--list", result.listPath, "File listing candidate fonts and directories, one path per line.")->check(CLI::ExistingFile)->option_text("FILE");
    search->add_option("--top", result.search.top, "Number of matches to print per reference, 20 by default.")->check(CLI::PositiveNumber)->option_text("N");
    search->add_option("--ppem-window", result.search.ppemWindow, "Sizes to try on either side of the estimated one, 2 by default.")->check(CLI::NonNegativeNumber)->option_text("N");
    search->add_flag("--exhaustive", result.search.exhaustive,
                     "Try every size within 12 pixels of the reference's height, every baseline, and ink offsets and extra advances "
                     "up to 4, instead of estimating them. Slow, for checking the estimates.");
    search->add_flag("--oblique", result.search.oblique, "Also try slanted renders of outline fonts, the way FreeType and GDI simulate italics. Doubles the search time.");
    search->add_option("--threads", result.search.threads, "Number of threads, one per core by default.")->check(CLI::PositiveNumber)->option_text("N");
    search->add_option("FONTS", result.inputs, "Candidate font files, and directories to search recursively for .ttf, .otf, .ttc, .otc, .tt, .pfb, .pfa, .dfont and .woff files.")->option_text(" ");

    app->parse(argc, argv, result.helpPrinted);
    result.render.mode = result.gray ? RASTER_GRAY : RASTER_MONO;
    return result;
}
