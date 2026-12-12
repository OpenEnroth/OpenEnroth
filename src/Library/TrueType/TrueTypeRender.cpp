#include "TrueTypeRender.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string>
#include <utility>

#include "Utility/Exception.h"

static constexpr int FIRST_CHAR = 0x20;
static constexpr int LAST_CHAR = 0xFF;
static constexpr uint8_t SHADOW_PIXEL = 1;
static constexpr uint8_t TEXT_PIXEL = 255;

/**
 * @param glyph                         Rendered glyph, emboldened if the settings ask for it.
 * @param settings                      Render settings.
 * @return                              Metrics and image of the glyph in a LOD font, with the shadow drawn in.
 */
static std::pair<LodFontMetrics, GrayscaleImage> makeLodGlyph(const FreeTypeGlyph &glyph, const TrueTypeFontSettings &settings) {
    LodFontMetrics metrics;
    int advance = glyph.advance + settings.extraAdvance;

    if (!glyph.image) {
        metrics.width = std::max(advance, LodFont::MIN_GLYPH_WIDTH);
        metrics.rightSpacing = advance - metrics.width;
        return {metrics, GrayscaleImage::solid(0, metrics.width, settings.height)};
    }

    int size = settings.effectSize;
    int padLeft = settings.shadow == FONT_SHADOW_OUTLINE ? size : 0;
    int padRight = settings.shadow == FONT_SHADOW_OUTLINE || settings.shadow == FONT_SHADOW_DROP ? size : 0;
    int width = padLeft + glyph.image.width() + padRight;

    GrayscaleImage image = GrayscaleImage::solid(0, width, settings.height);
    uint8_t ink = settings.shadow == FONT_SHADOW_ONLY ? SHADOW_PIXEL : TEXT_PIXEL;
    for (int y = 0; y < glyph.image.height(); y++) {
        int cellY = settings.baseline - glyph.top + y;
        if (cellY < 0 || cellY >= settings.height)
            continue;
        for (int x = 0; x < glyph.image.width(); x++)
            if (glyph.image[y][x])
                image[cellY][padLeft + x] = ink;
    }

    if (settings.shadow == FONT_SHADOW_DROP || settings.shadow == FONT_SHADOW_OUTLINE) {
        GrayscaleImage text = GrayscaleImage::copy(image);
        auto castShadow = [&](int x, int y) {
            if (x >= 0 && x < width && y >= 0 && y < settings.height && image[y][x] == 0)
                image[y][x] = SHADOW_PIXEL;
        };

        for (int y = 0; y < settings.height; y++) {
            for (int x = 0; x < width; x++) {
                if (text[y][x] != TEXT_PIXEL)
                    continue;

                if (settings.shadow == FONT_SHADOW_DROP) {
                    for (int d = 1; d <= size; d++)
                        castShadow(x + d, y + d);
                } else {
                    for (int dy = -size; dy <= size; dy++)
                        for (int dx = std::abs(dy) - size; dx <= size - std::abs(dy); dx++)
                            castShadow(x + dx, y + dy);
                }
            }
        }
    }

    metrics.leftSpacing = glyph.left + settings.inkOffset - padLeft;
    metrics.width = width;
    metrics.rightSpacing = advance - metrics.leftSpacing - width;
    return {metrics, std::move(image)};
}

LodFont renderLodFont(FreeTypeFace &face, const TrueTypeFontSettings &settings, TextEncoding encoding) {
    if (settings.height < LodFont::MIN_HEIGHT || settings.height > LodFont::MAX_HEIGHT)
        throw Exception("Can't make a LOD font of height {}", settings.height);

    face.setPixelSize(settings.ppem);

    LodFontHeader header;
    header.firstChar = FIRST_CHAR;
    header.lastChar = LAST_CHAR;
    header.fontHeight = settings.height;

    LodFontAtlas atlas;
    std::string pixels;
    for (int c = FIRST_CHAR; c <= LAST_CHAR; c++) {
        char32_t unicode = txt::encodedToChar32(static_cast<char>(c), encoding);
        std::optional<FreeTypeGlyph> glyph = face.render(unicode);
        if (!glyph)
            throw Exception("Can't render U+{:04X} at {} pixels per em", static_cast<uint32_t>(unicode), settings.ppem);
        if (settings.bold)
            glyph = simulateBold(*glyph, settings.effectSize);

        auto [metrics, image] = makeLodGlyph(*glyph, settings);
        if (!LodFont::isValidMetrics(metrics)) {
            throw Exception("Glyph for U+{:04X} doesn't fit a LOD font, it's {} pixels wide with spacings of {} and {}",
                            static_cast<uint32_t>(unicode), metrics.width, metrics.leftSpacing, metrics.rightSpacing);
        }

        atlas.metrics[c] = metrics;
        atlas.offsets[c] = pixels.size();
        pixels.append(reinterpret_cast<const char *>(image.pixels().data()), image.pixels().size());
    }

    return LodFont(header, atlas, Blob::fromString(std::move(pixels)));
}
