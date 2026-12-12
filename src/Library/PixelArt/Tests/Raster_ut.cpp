#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/PixelArt/Raster.h"

#include "MaskArt.h"

static Image<bool> plotted(int w, int h, const std::vector<Pointi> &pixels) {
    Image<bool> result = Image<bool>::solid(false, w, h);
    for (Pointi p : pixels)
        result[p] = true;
    return result;
}

UNIT_TEST(Raster, LineAlongAnAxis) {
    // A horizontal line through pixel centers should cover the pixels between its ends.
    EXPECT_EQ(linePixels({0.5, 1.5}, {4.5, 1.5}), std::vector<Pointi>({{0, 1}, {1, 1}, {2, 1}, {3, 1}, {4, 1}}));
}

UNIT_TEST(Raster, DiagonalHasNoLCorners) {
    // A 45 degree line that misses the pixel corners should still step diagonally, one pixel per row.
    EXPECT_EQ(linePixels({0.2, 0.7}, {4.2, 4.7}), std::vector<Pointi>({{0, 0}, {1, 1}, {2, 2}, {3, 3}, {4, 4}}));
}

UNIT_TEST(Raster, SlopeTwoToOne) {
    // A line of slope 1/2 should step one row every two pixels. It crosses the row borders exactly at pixel centers,
    // and goes down at each of them.
    EXPECT_EQ(artFromMask(plotted(7, 4, linePixels({0.5, 0.5}, {6.5, 3.5}))), art({
        "#......",
        ".##....",
        "...##..",
        ".....##",
    }));
}

UNIT_TEST(Raster, CircleIsSymmetric) {
    // A midpoint circle should mirror onto itself about its center's row, its column and both diagonals.
    for (int radius = 1; radius <= 9; radius++) {
        std::vector<Pointi> pixels = circlePixels({10, 10}, radius);
        for (Pointi p : pixels) {
            int dx = p.x - 10;
            int dy = p.y - 10;
            EXPECT_TRUE(std::ranges::contains(pixels, Pointi(10 - dx, 10 + dy)));
            EXPECT_TRUE(std::ranges::contains(pixels, Pointi(10 + dx, 10 - dy)));
            EXPECT_TRUE(std::ranges::contains(pixels, Pointi(10 + dy, 10 + dx)));
            EXPECT_LE(std::abs(std::hypot(dx, dy) - radius), 0.5);
        }
        EXPECT_TRUE(std::ranges::contains(pixels, Pointi(10 + radius, 10)));
        EXPECT_TRUE(std::ranges::contains(pixels, Pointi(10, 10 - radius)));
    }
}

UNIT_TEST(Raster, CircleOfRadiusTwo) {
    // A small circle should be drawn the midpoint way.
    EXPECT_EQ(artFromMask(plotted(5, 5, circlePixels({2, 2}, 2))), art({
        ".###.",
        "#...#",
        "#...#",
        "#...#",
        ".###.",
    }));
}

UNIT_TEST(Raster, FloodOutside) {
    // The fill from the border should stay out of a closed outline and leak through a gap.
    Image<bool> closed = maskFromArt({
        ".....",
        ".###.",
        ".#.#.",
        ".###.",
        ".....",
    });
    Image<bool> open = maskFromArt({
        ".....",
        ".#.#.",
        ".#.#.",
        ".###.",
        ".....",
    });

    EXPECT_EQ(artFromMask(floodOutside(closed)), art({
        "#####",
        "#...#",
        "#...#",
        "#...#",
        "#####",
    }));
    EXPECT_TRUE(floodOutside(open)[2][2]);
}
