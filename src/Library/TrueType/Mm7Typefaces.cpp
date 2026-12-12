#include "Mm7Typefaces.h"

#include <algorithm>

#include "Utility/String/Ascii.h"
#include "Utility/System/Path.h"
#include "Utility/Exception.h"

#include "FreeTypeFace.h"
#include "TrueTypeRender.h"

/**
 * English MM7 fonts, the typefaces they were rendered from, and the settings of a mono FreeType render that matches
 * each font but for a few pixels. MM7 widens every glyph by the room its shadow takes, so the ink offset and extra
 * advance follow from the shadow. `calig.fnt` and `legal.fnt` are not loaded by the game, they are here so that
 * every font in `icons.lod` is covered.
 */
static constexpr Mm7Typeface MM7_TYPEFACES[] = {
    {"arrus.fnt",    "Bookman Old Style Italic.ttf", {.ppem = 16, .baseline = 14, .height = 19, .extraAdvance = 1, .shadow = FONT_SHADOW_DROP}, 0x540D66DDB4F379CC},
    {"autonote.fnt", "verdana.ttf",                  {.ppem = 15, .baseline = 15, .height = 18, .shadow = FONT_SHADOW_ONLY}, 0x1FBFA4414F5C498E},
    {"book.fnt",     "CHAUCER.TTF",                  {.ppem = 19, .baseline = 19, .height = 25, .inkOffset = 1, .extraAdvance = 2, .shadow = FONT_SHADOW_OUTLINE}, 0xBA662AF11357BF67},
    {"book2.fnt",    "Elfring Elite Normal.ttf",     {.ppem = 24, .baseline = 23, .height = 30, .inkOffset = 1, .extraAdvance = 2, .shadow = FONT_SHADOW_OUTLINE}, 0x9F8E5E4067B019A6},
    {"calig.fnt",    "calg421n.ttf",                 {.ppem = 21, .baseline = 21, .height = 27, .extraAdvance = 1, .shadow = FONT_SHADOW_DROP}, 0xEFBC52F37517B0E9},
    {"cchar.fnt",    "QuillScript-Normal.ttf",       {.ppem = 24, .baseline = 21, .height = 29, .extraAdvance = 1, .shadow = FONT_SHADOW_DROP}, 0x2AB0A1DE4D325576},
    {"comic.fnt",    "comic.ttf",                    {.ppem = 13, .baseline = 14, .height = 19, .extraAdvance = 1, .shadow = FONT_SHADOW_DROP}, 0x1BD804FDA512BB3F},
    {"create.fnt",   "calg810n.ttf",                 {.ppem = 13, .baseline = 13, .height = 18, .extraAdvance = 1, .shadow = FONT_SHADOW_DROP}, 0x85103ED04427FF54},
    {"endgame.fnt",  "calg421n.ttf",                 {.ppem = 16, .bold = true, .baseline = 16, .height = 20, .shadow = FONT_SHADOW_NONE}, 0x3D458343EFEBF138},
    {"legal.fnt",    "verdana.ttf",                  {.ppem = 11, .baseline = 12, .height = 15, .inkOffset = 1, .extraAdvance = 2, .shadow = FONT_SHADOW_OUTLINE}, 0x4D80AE98ED4E8484},
    {"lucida.fnt",   "verdanai.ttf",                 {.ppem = 13, .baseline = 13, .height = 17, .extraAdvance = 1, .shadow = FONT_SHADOW_DROP}, 0x1933D900249B22AC},
    {"quick.fnt",    "calg810n.ttf",                 {.ppem = 15, .bold = true, .baseline = 15, .height = 20, .inkOffset = 1, .extraAdvance = 2, .shadow = FONT_SHADOW_OUTLINE}, 0x35DD71BB262866B2},
    {"smallnum.fnt", "verdana.ttf",                  {.ppem = 11, .baseline = 11, .height = 14, .extraAdvance = 1, .shadow = FONT_SHADOW_DROP}, 0x6DEED0C85513C0E2},
    {"spell.fnt",    "calg810n.ttf",                 {.ppem = 12, .baseline = 12, .height = 16, .shadow = FONT_SHADOW_NONE}, 0xE01738455A0CBCEC},
};

std::span<const Mm7Typeface> mm7Typefaces() {
    return MM7_TYPEFACES;
}

const Mm7Typeface *findMm7Typeface(std::string_view font) {
    auto pos = std::ranges::find_if(MM7_TYPEFACES, [&](std::string_view name) { return ascii::noCaseEquals(name, font); }, &Mm7Typeface::font);
    return pos == std::ranges::end(MM7_TYPEFACES) ? nullptr : pos;
}

LodFont renderMm7Font(std::string_view font, float scale, PathView typefacePath) {
    const Mm7Typeface *typeface = findMm7Typeface(font);
    if (!typeface)
        throw Exception("No typeface is known for font '{}'", font);

    FreeTypeFace face(Blob::fromFile(typefacePath / typeface->file));
    return renderLodFont(face, typeface->settings.scaled(scale), ENCODING_WINDOWS_1252);
}

uint64_t mm7FontFingerprint(const LodFont &font) {
    uint64_t result = 0xCBF29CE484222325ull;
    auto mix = [&](int value) {
        for (int i = 0; i < 4; i++) {
            result ^= (static_cast<uint32_t>(value) >> (8 * i)) & 0xFF;
            result *= 0x100000001B3ull;
        }
    };

    mix(font.height());
    for (int c = 0; c < 256; c++) {
        const LodFontMetrics &metrics = font.metrics(static_cast<char>(c));
        mix(metrics.leftSpacing);
        mix(metrics.width);
        mix(metrics.rightSpacing);
        GrayscaleImageView image = font.image(static_cast<char>(c));
        for (int y = 0; y < image.height(); y++)
            for (int x = 0; x < image.width(); x++)
                mix(image[y][x]);
    }
    return result;
}
