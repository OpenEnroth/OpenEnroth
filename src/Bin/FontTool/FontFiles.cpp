#include "FontFiles.h"

#include <algorithm>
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
#include "Utility/String/Transformations.h"
#include "Utility/Streams/FileOutputStream.h"

#include "Bin/LodTool/ArchiveReader.h"

static Font recolorShadowAsText(const Font &font) {
    FontBuilder result(font.height(), font.baseline());
    for (int i = 0; i < font.size(); i++) {
        GrayscaleImage image = GrayscaleImage::copy(font.image(i).pixels().data(), font.image(i).size());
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
        return Font::fromLodFont(lod::decodeFont(data), encoding);
    default:
        throw Exception("'{}' is not a font", path.displayString());
    }
}

void writeFont(PathView path, const Font &font) {
    std::string extension = ascii::toLower(path.extension());
    if (extension != ".png" && extension != ".bdf")
        throw Exception("Can't write a font to '{}', only .bdf and .png are supported", path.displayString());

    if (extension == ".png") {
        writeFile(path, png::encode(renderFontSheet(font)));
        return;
    }

    std::string name = replaceAll(path.stem(), '-', '_');
    if (inkColorIndex(font) == 1) {
        writeFile(path, bdf::encode(font, name));
    } else {
        writeFile(path, bdf::encode(recolorShadowAsText(font), name)); // BDF stores only the text color.
    }
}

void writeFile(PathView path, const Blob &data) {
    FileOutputStream output(path);
    output.write(data);
    output.close();
}

uint8_t inkColorIndex(const Font &font) {
    for (int i = 0; i < font.size(); i++)
        for (uint8_t pixel : font.image(i).pixels())
            if (pixel == 1)
                return 1;
    return 2;
}
