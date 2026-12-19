#include "Testing/Unit/UnitTest.h"

#include "Library/TrueType/FreeTypeFace.h"

UNIT_TEST(FreeTypeFace, SimulateBold) {
    // Fake bold should draw the glyph again at every shift up to the strength, and widen the advance by as much.
    FreeTypeGlyph glyph;
    glyph.left = 1;
    glyph.top = 5;
    glyph.advance = 4;
    glyph.image = GrayscaleImage::solid(0, 2, 1);
    glyph.image[0][0] = 1;

    FreeTypeGlyph bold = simulateBold(glyph, 2);
    EXPECT_EQ(bold.left, 1);
    EXPECT_EQ(bold.top, 5);
    EXPECT_EQ(bold.advance, 6);
    ASSERT_EQ(bold.image.width(), 4);
    ASSERT_EQ(bold.image.height(), 1);
    EXPECT_EQ(bold.image[0][0], 1);
    EXPECT_EQ(bold.image[0][1], 1);
    EXPECT_EQ(bold.image[0][2], 1);
    EXPECT_EQ(bold.image[0][3], 0);
}

UNIT_TEST(FreeTypeFace, SimulateBoldBlank) {
    // Fake bold of a glyph with no ink, like a space, should only widen the advance.
    FreeTypeGlyph glyph;
    glyph.advance = 5;

    FreeTypeGlyph bold = simulateBold(glyph, 1);
    EXPECT_EQ(bold.advance, 6);
    EXPECT_FALSE(bold.image);
}
