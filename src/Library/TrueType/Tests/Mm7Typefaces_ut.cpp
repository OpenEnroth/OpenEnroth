#include <string_view>

#include "Testing/Unit/UnitTest.h"

#include "Library/TrueType/Mm7Typefaces.h"

UNIT_TEST(Mm7Typefaces, AllFontsCovered) {
    // Every font in English MM7's icons.lod should have a typeface.
    for (std::string_view font : {"arrus.fnt", "autonote.fnt", "book.fnt", "book2.fnt", "calig.fnt", "cchar.fnt", "comic.fnt", "create.fnt",
                                  "endgame.fnt", "legal.fnt", "lucida.fnt", "quick.fnt", "smallnum.fnt", "spell.fnt"})
        EXPECT_NE(findMm7Typeface(font), nullptr) << font;
}

UNIT_TEST(Mm7Typefaces, Find) {
    // Lookup should ignore case, like the font lookup in icons.lod, and should find nothing for an unknown font.
    const Mm7Typeface *typeface = findMm7Typeface("ARRUS.FNT");
    ASSERT_NE(typeface, nullptr);
    EXPECT_EQ(typeface->font, "arrus.fnt");
    EXPECT_EQ(typeface->file, "Bookman Old Style Italic.ttf");

    EXPECT_EQ(findMm7Typeface("arrus"), nullptr);
    EXPECT_EQ(findMm7Typeface("mm7.fnt"), nullptr);
}

UNIT_TEST(Mm7Typefaces, SpacingIsShadowRoom) {
    // Every font's ink offset and extra advance should be the room its shadow takes, which is what scaling relies on.
    for (const Mm7Typeface &typeface : mm7Typefaces()) {
        const TrueTypeFontSettings &settings = typeface.settings;
        EXPECT_EQ(settings.effectSize, 1) << typeface.font;
        switch (settings.shadow) {
        case FONT_SHADOW_NONE:
        case FONT_SHADOW_ONLY:
            EXPECT_EQ(settings.inkOffset, 0) << typeface.font;
            EXPECT_EQ(settings.extraAdvance, 0) << typeface.font;
            break;
        case FONT_SHADOW_DROP:
            EXPECT_EQ(settings.inkOffset, 0) << typeface.font;
            EXPECT_EQ(settings.extraAdvance, 1) << typeface.font;
            break;
        case FONT_SHADOW_OUTLINE:
            EXPECT_EQ(settings.inkOffset, 1) << typeface.font;
            EXPECT_EQ(settings.extraAdvance, 2) << typeface.font;
            break;
        }
    }
}
