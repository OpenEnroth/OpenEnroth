#include "Testing/Unit/UnitTest.h"

#include "Library/Image/Palette.h"

UNIT_TEST(Palette, Solid) {
    // Every index should map to the one color.
    Palette palette = Palette::solid(Color(1, 2, 3, 4));
    EXPECT_EQ(palette.colors[0], Color(1, 2, 3, 4));
    EXPECT_EQ(palette.colors[255], Color(1, 2, 3, 4));
}

UNIT_TEST(Palette, Grayscale) {
    // Index `i` should map to an opaque gray of intensity `i`.
    Palette palette = Palette::grayscale();
    EXPECT_EQ(palette.colors[0], Color(0, 0, 0, 255));
    EXPECT_EQ(palette.colors[128], Color(128, 128, 128, 255));
    EXPECT_EQ(palette.colors[255], Color(255, 255, 255, 255));
}

UNIT_TEST(Palette, FromColors) {
    // The given colors should fill the first indices, and the tail color the rest.
    Palette palette = Palette::fromColors({Color(1, 2, 3), Color(4, 5, 6)}, Color(7, 8, 9));
    EXPECT_EQ(palette.colors[0], Color(1, 2, 3));
    EXPECT_EQ(palette.colors[1], Color(4, 5, 6));
    EXPECT_EQ(palette.colors[2], Color(7, 8, 9));
    EXPECT_EQ(palette.colors[255], Color(7, 8, 9));
    EXPECT_EQ(Palette::fromColors({}, Color(7, 8, 9)), Palette::solid(Color(7, 8, 9)));
}
