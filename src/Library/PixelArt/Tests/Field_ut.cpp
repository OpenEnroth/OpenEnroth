#include "Testing/Unit/UnitTest.h"

#include "Library/PixelArt/Field.h"

#include "MaskArt.h"

UNIT_TEST(Field, ExtendRingByRing) {
    // Each ring should average the neighbors known before it, not its own cells, and the next ring builds on it.
    Image<double> field = Image<double>::solid(0.0, 3, 3);
    field[0][0] = 0;
    field[0][2] = 12;
    Image<bool> known = maskFromArt({
        "#.#",
        "...",
        "...",
    });

    Image<double> extended = extendField(field, known);
    EXPECT_EQ(extended[0][1], 6);
    EXPECT_EQ(extended[1][0], 0);
    EXPECT_EQ(extended[1][1], 6);
    EXPECT_EQ(extended[1][2], 12);
    EXPECT_EQ(extended[2][0], 3);
    EXPECT_EQ(extended[2][1], 6);
    EXPECT_EQ(extended[2][2], 9);
}

UNIT_TEST(Field, ExtendMean) {
    // A cell between known cells should take their mean, diagonal ones included.
    Image<double> field = Image<double>::solid(0.0, 3, 3);
    field[0][0] = 1;
    field[0][2] = 2;
    field[2][1] = 6;
    Image<bool> known = maskFromArt({
        "#.#",
        "...",
        ".#.",
    });

    Image<double> extended = extendField(field, known);
    EXPECT_EQ(extended[1][1], 3);
    EXPECT_EQ(extended[0][1], 1.5);
    EXPECT_EQ(extended[1][0], 3.5);
}

UNIT_TEST(Field, ExtendNothingKnown) {
    // With nothing known the extended field should be zero.
    Image<double> field = Image<double>::solid(5.0, 2, 2);
    Image<bool> known = maskFromArt({"..", ".."});

    Image<double> extended = extendField(field, known);
    EXPECT_EQ(extended[1][1], 0);
}

UNIT_TEST(Field, Bilinear) {
    // Sampling should return the cell value at a cell center and interpolate between centers.
    Image<double> field = Image<double>::solid(0.0, 2, 2);
    field[0][0] = 0;
    field[0][1] = 4;
    field[1][0] = 8;
    field[1][1] = 12;

    EXPECT_EQ(sampleBilinear(field, 0.5, 0.5), 0);
    EXPECT_EQ(sampleBilinear(field, 1.5, 1.5), 12);
    EXPECT_EQ(sampleBilinear(field, 1.0, 0.5), 2);
    EXPECT_EQ(sampleBilinear(field, 1.0, 1.0), 6);
    EXPECT_EQ(sampleBilinear(field, 2.0, 0.5), 4); // Clamped past the last center.
}
