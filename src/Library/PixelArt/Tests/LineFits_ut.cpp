#include <cmath>
#include <numbers>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/PixelArt/LineFits.h"

#include "MaskArt.h"

static std::vector<PixelLineFit> fitsAt(const std::vector<PixelLineFit> &fits, Pointi pixel) {
    std::vector<PixelLineFit> result;
    for (const PixelLineFit &fit : fits)
        if (fit.pixel == pixel)
            result.push_back(fit);
    return result;
}

static bool isAlong(Vec2d direction, Vec2d axis) {
    return std::abs(direction.x * axis.y - direction.y * axis.x) < 1e-9;
}

UNIT_TEST(LineFits, LocalDiagonal) {
    // Every pixel of a 45 degree line should get the line's direction.
    Image<bool> line = maskFromArt({
        "#.....",
        ".#....",
        "..#...",
        "...#..",
        "....#.",
        ".....#",
    });

    std::vector<PixelLineFit> fits = localLineFits(line, 2, 0.45);
    ASSERT_EQ(fits.size(), 6);
    for (const PixelLineFit &fit : fits) {
        EXPECT_TRUE(isAlong(fit.direction, {1, 1}));
        EXPECT_FALSE(fit.side);
    }
}

UNIT_TEST(LineFits, LocalStopsAtJunctions) {
    // Pixels next to a junction should fit their own branch, and the pixels around the junction should get no fit.
    Image<bool> line = maskFromArt({
        ".........",
        ".........",
        "#########",
        "....#....",
        "....#....",
        "....#....",
        "....#....",
    });

    std::vector<PixelLineFit> fits = localLineFits(line, 2, 0.45);
    for (Pointi p : {Pointi(3, 2), Pointi(4, 2), Pointi(5, 2), Pointi(4, 3)})
        EXPECT_TRUE(fitsAt(fits, p).empty());
    for (Pointi p : {Pointi(1, 2), Pointi(2, 2), Pointi(6, 2), Pointi(7, 2)}) {
        ASSERT_EQ(fitsAt(fits, p).size(), 1);
        EXPECT_TRUE(isAlong(fitsAt(fits, p)[0].direction, {1, 0}));
    }
    for (Pointi p : {Pointi(4, 4), Pointi(4, 5), Pointi(4, 6)}) {
        ASSERT_EQ(fitsAt(fits, p).size(), 1);
        EXPECT_TRUE(isAlong(fitsAt(fits, p)[0].direction, {0, 1}));
    }
}

UNIT_TEST(LineFits, LocalRejectsZigzags) {
    // A zigzag one pixel high shouldn't pass as a line at a tight tolerance, and should at a loose one.
    Image<bool> line = maskFromArt({
        "#.#.#.#",
        ".#.#.#.",
    });

    EXPECT_TRUE(localLineFits(line, 2, 0.45).empty());
    EXPECT_EQ(localLineFits(line, 2, 1.0).size(), 7);
}

UNIT_TEST(LineFits, RunsAtACorner) {
    // The corner pixel of an L should get the line of each arm, each reaching from the corner into its own arm.
    Image<bool> line = maskFromArt({
        "#####",
        "....#",
        "....#",
        "....#",
        "....#",
    });

    std::vector<PixelLineFit> corner = fitsAt(runLineFits(line, 5, 0.45), {4, 0});
    ASSERT_EQ(corner.size(), 2);
    EXPECT_TRUE(isAlong(corner[0].direction, {1, 0}));
    ASSERT_TRUE(corner[0].side);
    EXPECT_EQ(*corner[0].side, Vec2d(-1, 0));
    EXPECT_TRUE(isAlong(corner[1].direction, {0, 1}));
    ASSERT_TRUE(corner[1].side);
    EXPECT_EQ(*corner[1].side, Vec2d(0, 1));
}
