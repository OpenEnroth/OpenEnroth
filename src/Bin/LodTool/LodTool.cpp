#include "LodToolOptions.h"

#include <cstdio>
#include <optional>
#include <string_view>
#include <utility>
#include <algorithm>
#include <vector>

#ifdef _WINDOWS
#   include <fcntl.h>
#   include <io.h>
#endif

#include "Library/FileSystem/Interface/NormalPath.h"
#include "Library/FileSystem/Lod/LodFileSystem.h"
#include "Library/Font/Font.h"
#include "Library/Font/FontSheet.h"
#include "Library/Image/ImageFunctions.h"
#include "Library/Image/Palette.h"
#include "Library/Image/Pcx.h"
#include "Library/Image/Png.h"
#include "Library/LodFormats/LodFormats.h"
#include "Library/Magic/Magic.h"

#include "Utility/String/Format.h"
#include "Utility/String/Ascii.h"
#include "Utility/System/Fs.h"
#include "Utility/Exception.h"
#include "Utility/UnicodeCrt.h"

static bool isArchive(MagicFileFormat format) {
    return format == MAGIC_LOD || format == MAGIC_VID || format == MAGIC_SND;
}

static bool isCompressed(MagicFileFormat format) {
    return format == MAGIC_LOD_COMPRESSED_DATA_MM6 || format == MAGIC_LOD_COMPRESSED_DATA_MM7 ||
           format == MAGIC_LOD_COMPRESSED_PSEUDO_IMAGE_MM6 || format == MAGIC_LOD_COMPRESSED_PSEUDO_IMAGE_MM8;
}

static Blob convertToPng(const Blob &data, PathView palettesLodPath) {
    switch (magic(data)) {
    case MAGIC_PNG:
        return Blob::copy(data); // `convert` can write over its input, and `data` maps it.
    case MAGIC_PCX:
        return png::encode(pcx::decode(data));
    case MAGIC_LOD_IMAGE_MM6:
    case MAGIC_LOD_IMAGE_MM8: {
        LodImage lodImage = lod::decodeImage(data);
        return png::encode(makeRgbaImage(lodImage.image, lodImage.palette));
    }
    case MAGIC_LOD_PALETTE_MM6: {
        Palette palette = lod::decodePalette(data);
        RgbaImage palImage = RgbaImage::uninitialized(256, 1);
        for (size_t i = 0; i < 256; i++)
            palImage[0][i] = palette.colors[i];
        return png::encode(palImage);
    }
    case MAGIC_LOD_SPRITE_MM6: {
        LodSprite lodSprite = lod::decodeSprite(data);
        if (palettesLodPath.isEmpty())
            return png::encode(lodSprite.image);

        LodFileSystem palettes(fs::read(palettesLodPath));
        Palette palette = lod::decodePalette(palettes.read(fmt::format("pal{:03}", lodSprite.paletteId)));
        return png::encode(makeRgbaImage(lodSprite.image, palette));
    }
    case MAGIC_LOD_FONT_MM6:
    case MAGIC_LOD_FONT_MM6_COMPACT:
        return png::encode(renderFontSheet(Font::fromLodFont(lod::decodeFont(data), ENCODING_ISO_8859_1),
                                           Palette::fromColors({Color(0, 0, 0), Color(255, 255, 255), Color(128, 128, 128)}, Color(0, 0, 0)))); // White text, gray shadow.
    default:
        throw Exception("Can't convert {} '{}' to png", formatDescription(magic(data)), data.displayPath());
    }
}

static bool isFileName(std::string_view name) {
    NormalPath path(name);
    return !name.empty() && !name.contains('/') && path.str() == name && path.isAccessible();
}

static int runLs(const LodToolOptions &options) {
    PathView tail;
    PathView head = fs::walk(options.path, &tail);
    FileType headType = fs::stat(head).type;
    Blob data = headType == FILE_REGULAR ? fs::read(head) : Blob();
    std::optional<LodFileSystem> archive;
    if (isArchive(magic(data)))
        archive.emplace(std::move(data));

    FileType entryType = archive ? archive->stat(tail).type : FILE_INVALID;

    if (tail.isEmpty() && headType == FILE_DIRECTORY) {
        std::vector<DirectoryEntry> entries = fs::ls(head);
        std::ranges::sort(entries, std::ranges::less(), &DirectoryEntry::name);
        for (const DirectoryEntry &entry : entries)
            fmt::println("{}", entry.name);
    } else if (tail.isEmpty() && archive) {
        for (const DirectoryEntry &entry : archive->ls(""))
            fmt::println("{}", entry.name);
    } else if (tail.isEmpty() && headType == FILE_REGULAR) {
        fmt::println("{}", options.path); // Same as ls on a file.
    } else if (entryType == FILE_REGULAR) {
        fmt::println("{}", tail);
    } else {
        throw Exception("'{}' doesn't exist", options.path.displayString());
    }
    return 0;
}

static int runCat(const LodToolOptions &options) {
    Blob data = LodFileSystem::readMaybeThroughArchive(options.path);
    if (!options.raw)
        data = lod::decodeMaybeCompressed(data);

#ifdef _WINDOWS
    _setmode(_fileno(stdout), _O_BINARY);
#endif

    if (!data.empty() && fwrite(data.data(), data.size(), 1, stdout) != 1)
        return 1;
    return 0;
}

static int runExtract(const LodToolOptions &options) {
    Blob data = LodFileSystem::readMaybeThroughArchive(options.path);
    if (!isArchive(magic(data)))
        throw Exception("'{}' is not a LOD, VID or SND archive, use cat to decompress a single file", options.path);

    LodFileSystem archive(std::move(data));
    std::vector<DirectoryEntry> entries = archive.ls("");
    for (const DirectoryEntry &entry : entries)
        if (!isFileName(entry.name))
            throw Exception("Entry '{}' in '{}' is not a valid file name", entry.name, options.path);

    fs::mkdirs(options.output);
    for (const DirectoryEntry &entry : entries) {
        Blob contents = archive.read(entry.name);
        fs::write(options.output / entry.name, options.raw ? std::move(contents) : lod::decodeMaybeCompressed(contents));
    }
    return 0;
}

static int runConvert(const LodToolOptions &options) {
    if (ascii::toLower(options.output.extension()) != ".png")
        throw Exception("Can't convert to '{}', only png output is supported", options.output);

    Blob data = lod::decodeMaybeCompressed(LodFileSystem::readMaybeThroughArchive(options.path));
    fs::write(options.output, convertToPng(data, options.palettesLodPath));
    return 0;
}

static int runMagic(const LodToolOptions &options) {
    Blob data = LodFileSystem::readMaybeThroughArchive(options.path);
    MagicFileFormat format = magic(data);
    if (!isCompressed(format)) {
        fmt::println("{}", formatDescription(format));
        return 0;
    }

    fmt::println("{} containing {}", formatDescription(format), formatDescription(magic(lod::decodeMaybeCompressed(data))));
    return 0;
}

int main(int argc, char **argv) {
    try {
        UnicodeCrt _(argc, argv);
        LodToolOptions options = LodToolOptions::parse(argc, argv);
        if (options.helpPrinted)
            return 1;

        switch (options.subcommand) {
        default: assert(false); [[fallthrough]];
        case LodToolOptions::SUBCOMMAND_LS: return runLs(options);
        case LodToolOptions::SUBCOMMAND_CAT: return runCat(options);
        case LodToolOptions::SUBCOMMAND_EXTRACT: return runExtract(options);
        case LodToolOptions::SUBCOMMAND_CONVERT: return runConvert(options);
        case LodToolOptions::SUBCOMMAND_MAGIC: return runMagic(options);
        }
    } catch (const std::exception &e) {
        fmt::print(stderr, "{}\n", e.what());
        return 1;
    }
}
