#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/PixelArt/Raster.h"
#include "Library/PixelArt/Thinning.h"

#include "MaskArt.h"

static bool hasBlock(ImageView<bool> mask) {
    for (int y = 0; y + 1 < mask.height(); y++)
        for (int x = 0; x + 1 < mask.width(); x++)
            if (mask[y][x] && mask[y][x + 1] && mask[y + 1][x] && mask[y + 1][x + 1])
                return true;
    return false;
}

UNIT_TEST(Thinning, ThickRingStaysARing) {
    // Thinning a thick ring should leave a ring one pixel wide that still encloses its hole.
    Image<bool> ring = maskFromArt({
        "..........",
        ".########.",
        ".########.",
        ".##....##.",
        ".##....##.",
        ".##....##.",
        ".########.",
        ".########.",
        "..........",
    });

    Image<bool> thinned = thin(ring);
    EXPECT_FALSE(hasBlock(thinned));
    EXPECT_FALSE(floodOutside(thinned)[4][4]);
    for (int y = 0; y < ring.height(); y++)
        for (int x = 0; x < ring.width(); x++)
            if (thinned[y][x])
                EXPECT_TRUE(ring[y][x]);
}

UNIT_TEST(Thinning, BarThinsToOneRow) {
    // A bar three pixels thick should thin to one row, keeping its length.
    Image<bool> bar = maskFromArt({
        "..........",
        ".########.",
        ".########.",
        ".########.",
        "..........",
    });

    EXPECT_EQ(artFromMask(thin(bar)), art({
        "..........",
        "..........",
        "..........",
        ".########.",
        "..........",
    }));
}

UNIT_TEST(Thinning, KeepingEndsKeepsTheLength) {
    // A line two pixels wide should keep its length when thinned with its ends kept, and wear away from its free
    // ends when thinned without.
    Image<bool> line = maskFromArt({
        "......",
        ".##...",
        ".##...",
        ".##...",
        ".##...",
        ".##...",
        ".##...",
        "......",
    });

    EXPECT_EQ(artFromMask(thinKeepingEnds(line)), art({
        "......",
        "..#...",
        ".#....",
        ".#....",
        ".#....",
        ".#....",
        "..#...",
        "......",
    }));
    EXPECT_EQ(artFromMask(thin(line)), art({
        "......",
        "......",
        "......",
        "......",
        "......",
        "......",
        ".##...",
        "......",
    }));
}

UNIT_TEST(Thinning, PreferredPixelsStay) {
    // Thinning should keep the preferred pixels where the topology allows a choice.
    Image<bool> line = maskFromArt({
        "........",
        ".######.",
        ".######.",
        "........",
    });
    Image<bool> preferred = maskFromArt({
        "........",
        ".######.",
        "........",
        "........",
    });

    EXPECT_EQ(artFromMask(thinPreferring(line, preferred)), art({
        "........",
        ".######.",
        "........",
        "........",
    }));
}

UNIT_TEST(Thinning, TrimTails) {
    // A one pixel tick that the line bends out to meet should become a tick off a straight line.
    Image<bool> skeleton = maskFromArt({
        "...#...",
        "...#...",
        "###.###",
    });

    EXPECT_EQ(artFromMask(trimTails(skeleton)), art({
        ".......",
        "...#...",
        "#######",
    }));
}
