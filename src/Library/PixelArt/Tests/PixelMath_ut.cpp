#include "Testing/Unit/UnitTest.h"

#include "Library/PixelArt/PixelMath.h"

UNIT_TEST(PixelMath, RoundHalfEven) {
    // Halves should round to the even neighbor, everything else to the nearest integer.
    EXPECT_EQ(roundHalfEven(2.5), 2);
    EXPECT_EQ(roundHalfEven(3.5), 4);
    EXPECT_EQ(roundHalfEven(-2.5), -2);
    EXPECT_EQ(roundHalfEven(-3.5), -4);
    EXPECT_EQ(roundHalfEven(2.51), 3);
    EXPECT_EQ(roundHalfEven(-0.4), 0);
}

UNIT_TEST(PixelMath, FloorMod) {
    // The remainder should take the sign of the divisor.
    EXPECT_EQ(floorMod(7, 3), 1);
    EXPECT_EQ(floorMod(-1, 3), 2);
    EXPECT_EQ(floorMod(1, -3), -2);
    EXPECT_EQ(floorMod(5.5, -2), -0.5);
    EXPECT_EQ(floorMod(6, 3), 0);
}

UNIT_TEST(PixelMath, Angles) {
    // Degrees and radians should convert both ways.
    EXPECT_DOUBLE_EQ(toDegrees(std::numbers::pi / 2), 90);
    EXPECT_DOUBLE_EQ(toRadians(180), std::numbers::pi);
}
