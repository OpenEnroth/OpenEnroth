#include "Testing/Unit/UnitTest.h"

#include "Library/TrueType/TrueTypeFontSettings.h"

static TrueTypeFontSettings testSettings(FontShadow shadow, int inkOffset, int extraAdvance) {
    return {.ppem = 16, .bold = true, .baseline = 14, .height = 19, .inkOffset = inkOffset, .extraAdvance = extraAdvance, .shadow = shadow};
}

UNIT_TEST(TrueTypeFontSettings, ScaledByOne) {
    // Settings scaled by 1 should stay as they are.
    TrueTypeFontSettings settings = testSettings(FONT_SHADOW_OUTLINE, 1, 2);
    EXPECT_EQ(settings.scaled(1.0f), settings);
}

UNIT_TEST(TrueTypeFontSettings, ScaledByOneAndHalf) {
    // At 1.5x the sizes should round to the nearest pixel, halves up, and the shadow should take two pixels, with a
    // row more of height for the wider shadow.
    TrueTypeFontSettings expected = {.ppem = 24, .bold = true, .baseline = 21, .height = 30, .inkOffset = 0, .extraAdvance = 2,
                                     .shadow = FONT_SHADOW_DROP, .effectSize = 2};
    EXPECT_EQ(testSettings(FONT_SHADOW_DROP, 0, 1).scaled(1.5f), expected);
}

UNIT_TEST(TrueTypeFontSettings, ScaledOutline) {
    // Ink offset and extra advance should keep a pixel of outline on each side for every pixel of effect size.
    for (float scale : {1.5f, 2.0f, 3.0f}) {
        TrueTypeFontSettings scaled = testSettings(FONT_SHADOW_OUTLINE, 1, 2).scaled(scale);
        EXPECT_EQ(scaled.inkOffset, scaled.effectSize);
        EXPECT_EQ(scaled.extraAdvance, 2 * scaled.effectSize);
    }
}

UNIT_TEST(TrueTypeFontSettings, ScaledDown) {
    // Below 1x the shadow and the fake bold should stay a pixel wide.
    TrueTypeFontSettings scaled = testSettings(FONT_SHADOW_DROP, 0, 1).scaled(0.4f);
    EXPECT_EQ(scaled.ppem, 6);
    EXPECT_EQ(scaled.effectSize, 1);
    EXPECT_EQ(scaled.extraAdvance, 1);
}
