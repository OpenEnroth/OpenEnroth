#include "FontToolOptions.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <optional>
#include <ranges>
#include <set>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "Library/Font/FontBuilder.h"
#include "Library/Font/Shadow.h"
#include "Library/Image/Png.h"

#include "Utility/Memory/Blob.h"
#include "Utility/Streams/FileOutputStream.h"
#include "Utility/String/Ascii.h"
#include "Utility/String/Encoding.h"
#include "Utility/String/Format.h"
#include "Utility/String/Split.h"
#include "Utility/String/Transformations.h"
#include "Utility/System/Fs.h"
#include "Utility/Exception.h"
#include "Utility/UnicodeCrt.h"

#include "Diff.h"
#include "FontFiles.h"
#include "FreeTypeFace.h"
#include "Render.h"
#include "Search.h"

static constexpr std::string_view FONT_EXTENSIONS[] = {
    ".ttf", ".otf", ".ttc", ".otc", ".tt", ".pfb", ".pfa", ".dfont", ".woff"
};

static std::u32string range(char32_t first, char32_t last) {
    std::u32string result;
    for (char32_t c = first; c <= last; c++)
        result += c;
    return result;
}

static std::u32string printableAscii() {
    return range(U'!', U'~');
}

static std::u32string cyrillic() {
    return U"Ё" + range(U'А', U'я') + U"ё";
}

static std::u32string defaultText() {
    return U" " + printableAscii() + range(0xA0, 0xFF) + cyrillic();
}

static std::u32string textOr(std::string_view text, std::u32string fallback) {
    return text.empty() ? std::move(fallback) : txt::encodedToUtf32(text, ENCODING_UTF8);
}

static void writePng(PathView path, const RgbaImage &image) {
    writeFile(path, png::encode(image));
}

static int runConvert(const FontToolOptions &options) {
    writeFont(options.output, readFont(options.input, options.encoding));
    return 0;
}

static int runMerge(const FontToolOptions &options) {
    std::vector<Font> fonts;
    for (const std::string &input : options.inputs)
        fonts.push_back(readFont(input, options.encoding));

    FontBuilder builder(fonts[0].height(), fonts[0].baseline());
    for (size_t i = 0; i < fonts.size(); i++) {
        if (fonts[i].height() != builder.height()) {
            throw Exception("Can't merge '{}' of height {} into a font of height {}", options.inputs[i],
                            fonts[i].height(), builder.height());
        }
        if (int rise = builder.baseline() - fonts[i].baseline(); rise != 0) {
            fmt::println(stderr, "'{}' has its baseline at row {}, the first font at row {}. Glyphs are copied as they are, "
                         "so its text will sit {} {} {} than the rest.", options.inputs[i], fonts[i].baseline(),
                         builder.baseline(), std::abs(rise), std::abs(rise) == 1 ? "row" : "rows", rise > 0 ? "higher" : "lower");
        }
        for (int j = 0; j < fonts[i].size(); j++)
            if (!builder.supports(fonts[i].character(j)))
                builder.add(fonts[i].character(j), fonts[i].metrics(j), fonts[i].image(j));
    }

    writeFont(options.output, std::move(builder).build());
    return 0;
}

static int runRender(const FontToolOptions &options) {
    if (options.render.baseline < 0 || options.render.baseline > options.render.height) {
        throw Exception("Baseline {} is outside of the glyph cell of height {}", options.render.baseline,
                        options.render.height);
    }
    if (options.shadow != SHADOW_NONE && ascii::toLower(PathView(options.output).extension()) != ".png")
        throw Exception("Can't draw a shadow into '{}', BDF fonts store only the text", options.output);

    FreeTypeLibrary library;
    FreeTypeFace face(library, Blob::fromFile(options.input), options.faceIndex);

    if (face.isScalable()) {
        if (!face.setPixelSize(options.render.ppem))
            throw Exception("Can't render '{}' at {} pixels per em", options.input, options.render.ppem);
    } else {
        if (options.render.oblique || options.render.mode == RASTER_GRAY)
            throw Exception("--oblique and --gray only work on outline fonts, '{}' is a bitmap font", options.input);
        std::optional<int> height = face.selectFirstStrike();
        if (!height)
            throw Exception("Can't select the size of bitmap font '{}'", options.input);
        if (face.strikeCount() > 1) {
            fmt::println(stderr, "Bitmap font '{}' has {} sizes, only the first one, {} pixels high, is used.", options.input,
                         face.strikeCount(), *height);
        }
        if (*height != options.render.ppem)
            throw Exception("Bitmap font '{}' is {} pixels high, pass --ppem {}", options.input, *height, *height);
    }

    RenderProblems problems;
    Font font = renderFont(face, textOr(options.text, defaultText()), options.render, &problems);
    if (!problems.missing.empty())
        fmt::println(stderr, "'{}' has no glyphs for: {}", options.input, txt::utf32ToEncoded(problems.missing, ENCODING_UTF8));
    if (!problems.failed.empty())
        fmt::println(stderr, "FreeType couldn't render the glyphs for: {}", txt::utf32ToEncoded(problems.failed, ENCODING_UTF8));
    if (!problems.cropped.empty()) {
        fmt::println(stderr, "Glyphs reach out of the glyph cell and were cut, check --baseline and --height: {}",
                     txt::utf32ToEncoded(problems.cropped, ENCODING_UTF8));
    }
    if (font.size() == 0)
        throw Exception("Nothing was rendered from '{}'", options.input);

    if (options.shadow != SHADOW_NONE)
        font = reshadow(font, options.shadow);

    writeFont(options.output, font);
    return 0;
}

static int runDiff(const FontToolOptions &options) {
    if (ascii::toLower(PathView(options.output).extension()) != ".png")
        throw Exception("Can't write a diff to '{}', only .png is supported", options.output);

    Font a = readFont(options.input, options.encoding);
    Font b = readFont(options.secondInput, options.encoding);
    writePng(options.output, renderFontDiff(a, b, textOr(options.text, defaultText()), options.scale));
    return 0;
}

static bool isFontFile(std::string_view name) {
    std::string lower = ascii::toLower(name);
    return std::ranges::any_of(FONT_EXTENSIONS, [&](std::string_view extension) { return lower.ends_with(extension); });
}

static bool markVisited(const Path &path, std::set<std::filesystem::path> *visited) {
    std::error_code error;
    std::filesystem::path canonical = std::filesystem::canonical(std::filesystem::path(path.native()), error);
    return error || visited->insert(std::move(canonical)).second;
}

static void collectFonts(const Path &path, std::set<std::filesystem::path> *visited, std::vector<std::string> *result) {
    if (!markVisited(path, visited))
        return;

    if (fs::stat(path).type != FILE_DIRECTORY) {
        result->push_back(path.str());
        return;
    }

    for (const DirectoryEntry &entry : fs::ls(path))
        if (entry.type == FILE_DIRECTORY || isFontFile(entry.name))
            collectFonts(path / entry.name, visited, result);
}

static int runSearch(const FontToolOptions &options) {
    std::vector<SearchReference> references;
    for (const std::string &path : options.references) {
        SearchReference &reference = references.emplace_back();
        reference.name = path;
        reference.font = readFont(path, options.encoding);
        reference.characters = textOr(options.text, printableAscii() + cyrillic());
    }

    std::vector<std::string> paths;
    std::set<std::filesystem::path> visited;
    for (const std::string &input : options.inputs)
        collectFonts(Path(PathView(input)), &visited, &paths);
    if (!options.listPath.empty()) {
        Blob list = Blob::fromFile(options.listPath);
        for (std::string_view line : split(list.str()).by('\n')) {
            if (line.ends_with('\r'))
                line.remove_suffix(1); // Lists written on Windows end their lines with CRLF.
            if (std::string_view path = trim(line); !path.empty())
                paths.emplace_back(path);
        }
    }
    fmt::println(stderr, "Searching {} font files for {} reference fonts.", paths.size(), references.size());

    SearchOptions searchOptions;
    searchOptions.top = options.top;
    searchOptions.ppemWindow = options.ppemWindow;
    searchOptions.exhaustive = options.exhaustive;
    searchOptions.oblique = options.oblique;
    searchOptions.threads = options.threads;

    std::vector<std::string> failures;
    std::vector<SearchResult> results = searchFonts(references, paths, searchOptions, &failures);

    fmt::println(stderr, "{} of {} font files couldn't be read.", failures.size(), paths.size());
    for (const std::string &failure : failures | std::views::take(20))
        fmt::println(stderr, "  {}", failure);
    if (failures.size() > 20)
        fmt::println(stderr, "  and {} more.", failures.size() - 20);

    for (size_t r = 0; r < references.size(); r++) {
        const SearchResult &result = results[r];
        fmt::println("\n{}: {} glyphs, {} ink pixels", references[r].name, result.glyphCount, result.inkPixels);
        for (const SearchMatch &match : result.matches) {
            fmt::println("  {:6}  widths {:3}/{:<3}  spacing {:3}/{:<3}  {} / {}  {}{}  {}", match.distance, match.exactWidths,
                         result.glyphCount, match.exactSpacing, result.glyphCount, match.family, match.style,
                         match.path, match.faceIndex > 0 ? fmt::format(" --face-index {}", match.faceIndex) : "",
                         match.settings.toString());
        }
    }

    return 0;
}

int main(int argc, char **argv) {
    try {
        UnicodeCrt _(argc, argv);
        FontToolOptions options = FontToolOptions::parse(argc, argv);
        if (options.helpPrinted)
            return 1;

        switch (options.subcommand) {
        case FontToolOptions::SUBCOMMAND_CONVERT: return runConvert(options);
        case FontToolOptions::SUBCOMMAND_MERGE: return runMerge(options);
        case FontToolOptions::SUBCOMMAND_RENDER: return runRender(options);
        case FontToolOptions::SUBCOMMAND_DIFF: return runDiff(options);
        case FontToolOptions::SUBCOMMAND_SEARCH: return runSearch(options);
        }
        return 1;
    } catch (const std::exception &e) {
        fmt::print(stderr, "{}\n", e.what());
        return 1;
    }
}
