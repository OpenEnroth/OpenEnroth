#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/PixelArt/Tracing.h"

#include "MaskArt.h"

UNIT_TEST(Tracing, RimOfABlock) {
    // The rim of a block should go clockwise from its top left pixel, through every pixel of its border once.
    Image<bool> mask = maskFromArt({
        ".....",
        ".###.",
        ".###.",
        ".###.",
        ".....",
    });

    std::vector<std::vector<Pointi>> rims = traceRims(mask);
    ASSERT_EQ(rims.size(), 1);
    EXPECT_EQ(rims[0], std::vector<Pointi>({{1, 1}, {2, 1}, {3, 1}, {3, 2}, {3, 3}, {2, 3}, {1, 3}, {1, 2}}));
}

UNIT_TEST(Tracing, RimPerPart) {
    // Every 8-connected part should get its own rim, in the order of its top left pixel, and a lone pixel none.
    Image<bool> mask = maskFromArt({
        "#...##",
        "....#.",
        ".#....",
        "..#..#",
    });

    std::vector<std::vector<Pointi>> rims = traceRims(mask);
    ASSERT_EQ(rims.size(), 2);
    EXPECT_EQ(rims[0], std::vector<Pointi>({{4, 0}, {5, 0}, {4, 1}}));
    EXPECT_EQ(rims[1], std::vector<Pointi>({{1, 2}, {2, 3}}));
}

UNIT_TEST(Tracing, Cracks) {
    // A ring's pixel edges should give a clockwise loop around it and a counterclockwise one around its hole.
    Image<bool> mask = maskFromArt({
        "###",
        "#.#",
        "###",
    });

    std::vector<std::vector<Pointi>> loops = traceCracks(mask);
    ASSERT_EQ(loops.size(), 2);
    EXPECT_EQ(loops[0], std::vector<Pointi>({{0, 0}, {1, 0}, {2, 0}, {3, 0}, {3, 1}, {3, 2}, {3, 3}, {2, 3}, {1, 3}, {0, 3}, {0, 2}, {0, 1}}));
    EXPECT_EQ(loops[1], std::vector<Pointi>({{2, 1}, {1, 1}, {1, 2}, {2, 2}}));
}

UNIT_TEST(Tracing, CracksKeepCornersApart) {
    // Two pixels touching at a corner should get a loop each.
    Image<bool> mask = maskFromArt({
        "#.",
        ".#",
    });

    std::vector<std::vector<Pointi>> loops = traceCracks(mask);
    ASSERT_EQ(loops.size(), 2);
    EXPECT_EQ(loops[0], std::vector<Pointi>({{0, 0}, {1, 0}, {1, 1}, {0, 1}}));
    EXPECT_EQ(loops[1], std::vector<Pointi>({{1, 1}, {2, 1}, {2, 2}, {1, 2}}));
}

UNIT_TEST(Tracing, ConcaveCorners) {
    // The inner corner of an L that a loop steps over diagonally should be put back.
    Image<bool> mask = maskFromArt({
        "#....",
        "#....",
        "#....",
        "#####",
    });

    std::vector<Pointi> cut = {{0, 0}, {0, 1}, {0, 2}, {1, 3}, {2, 3}};
    EXPECT_EQ(insertConcaveCorners(cut, mask), std::vector<Pointi>({{0, 0}, {0, 1}, {0, 2}, {0, 3}, {1, 3}, {2, 3}}));
}
