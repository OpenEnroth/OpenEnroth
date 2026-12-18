#include "FontFiles.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>

#include "Library/FileSystem/Lod/LodFileSystem.h"
#include "Library/Font/Bdf.h"
#include "Library/Font/FontBuilder.h"
#include "Library/Font/FontSheet.h"
#include "Library/Image/Png.h"
#include "Library/LodFormats/LodFormats.h"
#include "Library/Magic/Magic.h"

#include "Utility/Exception.h"
#include "Utility/Memory/Blob.h"
#include "Utility/String/Ascii.h"
#include "Utility/String/Format.h"
#include "Utility/System/Fs.h"


static Font recolorShadowOnlyGlyphs(const Font &font) {
    FontBuilder result(font.height(), font.baseline());
    for (int i = 0; i < font.size(); i++) {
        GrayscaleImage image = GrayscaleImage::copy(font.image(i).pixels().data(), font.image(i).size());
        if (!std::ranges::contains(image.pixels(), 1))
            std::ranges::replace(image.pixels(), 2, 1);
        result.add(font.character(i), font.metrics(i), std::move(image));
    }
    return std::move(result).build();
}

Font readFont(PathView path, TextEncoding encoding) {
    Blob data = lod::decodeMaybeCompressed(readFileOrArchiveEntry(path));
    switch (magic(data)) {
    case MAGIC_LOD_FONT_MM6:
    case MAGIC_LOD_FONT_MM6_COMPACT:
        return recolorShadowOnlyGlyphs(Font::fromLodFont(lod::decodeFont(data), encoding));
    case MAGIC_BDF_FONT:
        return bdf::decode(data);
    default:
        throw Exception("'{}' is not a LOD or BDF font", path.displayString());
    }
}

void checkFontOutput(PathView path, bool shadow) {
    std::string extension = ascii::toLower(path.extension());
    if (extension != ".png" && extension != ".bdf")
        throw Exception("Can't write a font to '{}', only .bdf and .png are supported", path.displayString());
    if (shadow && extension != ".png")
        throw Exception("--shadow only works with .png output, BDF fonts store only the text");
}

void writeFont(PathView path, const Font &font) {
    checkFontOutput(path, false);
    std::string extension = ascii::toLower(path.extension());

    if (font.size() == 0)
        throw Exception("Can't write a font without glyphs into '{}'", path.displayString());
    if (extension == ".bdf" && font.size() >= bdf::MAX_GLYPHS) {
        throw Exception("Can't write a font of {} glyphs into '{}', FreeType can't read BDF fonts of {} glyphs or more",
                        font.size(), path.displayString(), bdf::MAX_GLYPHS);
    }

    if (extension == ".png") {
        fs::write(path, png::encode(renderFontSheet(font)));
        return;
    }

    std::u32string negative;
    for (int i = 0; i < font.size(); i++) {
        const GlyphMetrics &metrics = font.metrics(i);
        if (metrics.leftSpacing + metrics.width + metrics.rightSpacing < 0)
            negative += font.character(i);
    }
    if (!negative.empty()) {
        fmt::println(stderr, "Glyphs for {} have a negative advance, written as 0 since FreeType reads it as 0 anyway.",
                     formatCharacters(negative));
    }
    fs::write(path, bdf::encode(font, path.stem()));
}

std::string formatCharacters(std::u32string_view characters) {
    std::string result;
    for (char32_t c : characters)
        result += fmt::format("{}U+{:04X}", result.empty() ? "" : " ", static_cast<uint32_t>(c));
    return result;
}

