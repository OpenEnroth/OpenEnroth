#include "FontToolOptions.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <expected>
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
#include "Render.h"
#include "Search.h"

static constexpr std::string_view FONT_EXTENSIONS[] = {
    ".ttf", ".otf", ".ttc", ".otc", ".tt", ".pfb", ".pfa", ".dfont", ".woff"
};

static std::u32string characterRange(char32_t first, char32_t last) {
    std::u32string result;
    for (char32_t c = first; c <= last; c++)
        result += c;
    return result;
}

static std::u32string printableAscii() {
    return characterRange(U'!', U'~');
}

static std::u32string cyrillic() {
    return U"Ё" + characterRange(U'А', U'я') + U"ё";
}

static std::u32string sortedUnique(std::u32string characters) {
    std::ranges::sort(characters);
    auto [tail, end] = std::ranges::unique(characters);
    characters.erase(tail, end);
    return characters;
}

static std::u32string charactersOfGameEncodings() {
    std::u32string result;
    for (TextEncoding encoding : {ENCODING_WINDOWS_1252, ENCODING_WINDOWS_1251}) {
        for (int byte = 0x20; byte <= 0xFF; byte++) {
            char32_t c = txt::encodedToChar32(static_cast<char>(byte), encoding);
            if (c != U'\uFFFD' && c != U'\x7F' && (c < 0x80 || c >= 0xA0)) // Skip unmapped bytes and control codes.
                result += c;
        }
    }
    return sortedUnique(std::move(result));
}

static std::u32string charactersOf(const Font &a, const Font &b) {
    std::u32string result;
    for (const Font *font : {&a, &b})
        for (int i = 0; i < font->size(); i++)
            result += font->character(i);
    return sortedUnique(std::move(result));
}

static std::u32string textOr(std::string_view text, std::u32string fallback) {
    if (text.empty())
        return fallback;

    std::u32string result;
    for (char32_t c : txt::encodedToUtf32(text, ENCODING_UTF8))
        if (!result.contains(c))
            result += c;
    return result;
}

static std::string formatCharacters(std::u32string_view characters) {
    std::string result;
    for (char32_t c : characters)
        result += fmt::format("{}U+{:04X}", result.empty() ? "" : " ", static_cast<uint32_t>(c));
    return result;
}

static void checkShadowOutput(const FontToolOptions &options) {
    if (options.shadow != SHADOW_NONE && ascii::toLower(options.output.extension()) != ".png")
        throw Exception("--shadow only works with .png output, BDF fonts store only the text");
}

static int runConvert(const FontToolOptions &options) {
    checkShadowOutput(options);
    Font font = readFont(options.input, options.encoding);
    if (options.shadow != SHADOW_NONE)
        font = reshadow(font, options.shadow);
    writeFont(options.output, font);
    return 0;
}

static int runMerge(const FontToolOptions &options) {
    std::vector<Font> fonts;
    for (const Path &input : options.inputs)
        fonts.push_back(readFont(input, options.encoding));

    FontBuilder builder(fonts[0].height(), fonts[0].baseline());
    for (size_t i = 0; i < fonts.size(); i++) {
        if (fonts[i].height() != builder.height()) {
            throw Exception("Can't merge '{}' of height {} into a font of height {}", options.inputs[i],
                            fonts[i].height(), builder.height());
        }

        int added = 0;
        for (int j = 0; j < fonts[i].size(); j++) {
            if (builder.supports(fonts[i].character(j)))
                continue;
            builder.add(fonts[i].character(j), fonts[i].metrics(j), fonts[i].image(j));
            added++;
        }

        if (int rise = builder.baseline() - fonts[i].baseline(); rise != 0 && added > 0) {
            fmt::println(stderr, "'{}' has its baseline at row {}, the first font at row {}. Glyphs are copied as they are, "
                         "so its text will sit {} {} {} than the rest.", options.inputs[i], fonts[i].baseline(),
                         builder.baseline(), std::abs(rise), std::abs(rise) == 1 ? "row" : "rows", rise > 0 ? "higher" : "lower");
        }
    }

    writeFont(options.output, std::move(builder).build());
    return 0;
}

static int runRender(const FontToolOptions &options) {
    if (options.render.baseline < 0 || options.render.baseline > options.render.height) {
        throw Exception("Baseline {} is outside of the glyph cell of height {}", options.render.baseline,
                        options.render.height);
    }
    checkShadowOutput(options);

    FreeTypeLibrary library;
    Blob data = fs::read(options.input);
    if (int faces = FreeTypeFace::faceCount(library, data); options.faceIndex >= faces)
        throw Exception("'{}' has {} faces, there's no face {}", options.input, faces, options.faceIndex);
    FreeTypeFace face(library, std::move(data), options.faceIndex);

    if (face.isScalable()) {
        if (std::expected<void, std::string> result = face.setPixelSize(options.render.ppem); !result) {
            throw Exception("Can't render '{}' at {} pixels per em: {}", options.input, options.render.ppem,
                            result.error());
        }
    } else {
        if (options.render.oblique)
            throw Exception("--oblique only works on outline fonts, '{}' is a bitmap font", options.input);
        int height = selectBitmapSize(face, options.input, options.faceIndex);
        if (height != options.render.ppem)
            throw Exception("Bitmap font '{}' is {} pixels high, pass --ppem {}", options.input, height, height);
    }

    std::u32string text = textOr(options.text, charactersOfGameEncodings());
    RenderProblems problems;
    Font font = renderFont(face, text, options.render, &problems);
    if (!problems.missing.empty() && !options.text.empty()) {
        fmt::println(stderr, "'{}' has no glyphs for {}", options.input, formatCharacters(problems.missing));
    } else if (!problems.missing.empty()) {
        fmt::println(stderr, "'{}' has no glyphs for {} of the {} default characters, pass --text to list them.",
                     options.input, problems.missing.size(), text.size());
    }
    if (!problems.failed.empty())
        fmt::println(stderr, "FreeType couldn't render the glyphs of '{}' for {}", options.input, formatCharacters(problems.failed));
    if (!problems.cropped.empty()) {
        fmt::println(stderr, "Glyphs for {} reach out of the glyph cell and were cut, check --baseline and --height",
                     formatCharacters(problems.cropped));
    }
    if (font.size() == 0)
        throw Exception("Nothing was rendered from '{}'", options.input);
    if (std::ranges::none_of(std::views::iota(0, font.size()), [&](int i) { return std::ranges::contains(font.image(i).pixels(), 1); }))
        fmt::println(stderr, "None of the glyphs rendered from '{}' has any ink.", options.input);

    if (options.shadow != SHADOW_NONE)
        font = reshadow(font, options.shadow);

    writeFont(options.output, font);
    return 0;
}

static int runDiff(const FontToolOptions &options) {
    if (ascii::toLower(options.output.extension()) != ".png")
        throw Exception("Can't write a diff to '{}', only .png is supported", options.output);

    Font a = readFont(options.input, options.encoding);
    Font b = readFont(options.secondInput, options.encoding);
    if (options.shadow != SHADOW_NONE) {
        a = reshadow(a, options.shadow);
        b = reshadow(b, options.shadow);
    }
    fs::write(options.output, png::encode(renderFontDiff(a, b, textOr(options.text, charactersOf(a, b)), options.scale)));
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

static void collectFonts(const Path &path, std::set<std::filesystem::path> *visited, std::vector<Path> *result) {
    if (!markVisited(path, visited))
        return;

    if (fs::stat(path).type != FILE_DIRECTORY) {
        result->push_back(path);
        return;
    }

    for (const DirectoryEntry &entry : fs::ls(path))
        if (entry.type == FILE_DIRECTORY || isFontFile(entry.name))
            collectFonts(path / entry.name, visited, result);
}

static int runSearch(const FontToolOptions &options) {
    std::vector<SearchReference> references;
    for (const Path &path : options.references) {
        SearchReference &reference = references.emplace_back();
        reference.name = path.displayString();
        reference.font = readFont(path, options.encoding);
        reference.characters = textOr(options.text, printableAscii() + cyrillic());
    }

    std::vector<Path> paths;
    std::set<std::filesystem::path> visited;
    for (const Path &input : options.inputs)
        collectFonts(input, &visited, &paths);
    if (!options.listPath.isEmpty()) {
        Blob list = fs::read(options.listPath);
        for (std::string_view line : split(list.str()).by('\n')) {
            if (line.ends_with('\r'))
                line.remove_suffix(1); // Lists written on Windows end their lines with CRLF.
            if (std::string_view path = trim(line); !path.empty())
                collectFonts(Path(PathView(path)), &visited, &paths);
        }
    }
    if (paths.empty())
        throw Exception("No fonts to search, pass font files, directories or --list");
    fmt::println(stderr, "Searching {} font files for {} reference fonts.", paths.size(), references.size());

    std::vector<std::string> failures;
    std::vector<SearchResult> results = searchFonts(references, paths, options.search, &failures);

    fmt::println(stderr, "{} of {} font files couldn't be read.", failures.size(), paths.size());
    for (const std::string &failure : failures | std::views::take(20))
        fmt::println(stderr, "  {}", failure);
    if (failures.size() > 20)
        fmt::println(stderr, "  and {} more.", failures.size() - 20);

    for (size_t r = 0; r < references.size(); r++) {
        const SearchResult &result = results[r];
        fmt::println("\n{}: {} glyphs, {} ink pixels", references[r].name, result.glyphCount, result.inkPixels);
        for (const SearchMatch &match : result.matches) {
            fmt::println("  distance {:6}  widths {:3}/{:<3}  spacing {:3}/{:<3}  {} / {}  {}{}  {}", match.distance,
                         match.exactWidths, result.glyphCount, match.exactSpacing, result.glyphCount, match.family,
                         match.style, match.path, match.faceIndex > 0 ? fmt::format(" --face-index {}", match.faceIndex) : "",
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
