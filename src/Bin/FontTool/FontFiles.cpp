#include "FontFiles.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>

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
#include "Utility/Streams/FileOutputStream.h"

#include "Bin/LodTool/ArchiveReader.h"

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
    Blob data = lod::decodeMaybeCompressed(ArchiveReader::readFile(path));
    if (bdf::detect(data))
        return bdf::decode(data);

    switch (magic(data)) {
    case MAGIC_LOD_FONT_MM6:
    case MAGIC_LOD_FONT_MM6_COMPACT:
        return recolorShadowOnlyGlyphs(Font::fromLodFont(lod::decodeFont(data), encoding));
    default:
        throw Exception("'{}' is not a LOD or BDF font", path.displayString());
    }
}

static std::string bdfFamilyName(std::string_view stem) {
    std::string result(stem);
    for (char &c : result)
        if (!ascii::isLower(c) && !ascii::isUpper(c) && !(c >= '0' && c <= '9'))
            c = '_';
    return result;
}

void writeFont(PathView path, const Font &font) {
    std::string extension = ascii::toLower(path.extension());
    if (extension != ".png" && extension != ".bdf")
        throw Exception("Can't write a font to '{}', only .bdf and .png are supported", path.displayString());

    if (extension == ".png") {
        if (font.size() == 0)
            throw Exception("Can't draw a font without glyphs into '{}'", path.displayString());
        writeFile(path, png::encode(renderFontSheet(font)));
        return;
    }

    for (int i = 0; i < font.size(); i++) {
        const GlyphMetrics &metrics = font.metrics(i);
        int advance = metrics.leftSpacing + metrics.width + metrics.rightSpacing;
        if (advance < 0) {
            fmt::println(stderr, "U+{:04X} has an advance of {}, it's written as 0 since FreeType can't read a negative one.",
                         static_cast<uint32_t>(font.character(i)), advance);
        }
    }
    writeFile(path, bdf::encode(font, bdfFamilyName(path.stem())));
}

void writeFile(PathView path, const Blob &data) {
    FileOutputStream output(path);
    output.write(data);
    output.close();
}
