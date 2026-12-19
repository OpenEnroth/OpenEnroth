#include <optional>

#include "Testing/Unit/UnitTest.h"

#include "Library/PixelArt/Mirror.h"

#include "MaskArt.h"

UNIT_TEST(Mirror, Vertical) {
    // The left half, the axis column included, should be mirrored onto the right half, which is dropped.
    Image<bool> mask = maskFromArt({
        "#....##",
        ".#..#..",
        "..##...",
    });

    EXPECT_EQ(artFromMask(mirrorMask(mask, MIRROR_AXIS_VERTICAL, 6)), art({
        "#.....#",
        ".#...#.",
        "..###..",
    }));
}

UNIT_TEST(Mirror, BetweenColumns) {
    // An odd k should put the mirror line between two columns.
    Image<bool> mask = maskFromArt({
        "##..",
        ".#..",
    });

    EXPECT_EQ(artFromMask(mirrorMask(mask, MIRROR_AXIS_VERTICAL, 3)), art({
        "####",
        ".##.",
    }));
}

UNIT_TEST(Mirror, Diagonals) {
    // A rising diagonal should keep the top left side, a falling one the top right side.
    Image<bool> mask = maskFromArt({
        "##.",
        "#..",
        "...",
    });

    EXPECT_EQ(artFromMask(mirrorMask(mask, MIRROR_AXIS_RISING_DIAGONAL, 2)), art({
        "##.",
        "#.#",
        ".##",
    }));

    Image<bool> other = maskFromArt({
        "..#",
        "#..",
        "...",
    });
    EXPECT_EQ(artFromMask(mirrorMask(other, MIRROR_AXIS_FALLING_DIAGONAL, 0)), art({
        "..#",
        "...",
        "#..",
    }));
}

UNIT_TEST(Mirror, FindVertical) {
    // An arrow drawn symmetric about a column should be found symmetric about it.
    Image<bool> shape = maskFromArt({
        "...#...",
        "..###..",
        ".#####.",
        "...#...",
        "...#...",
    });
    Image<bool> lines = maskFromArt({
        "...#...",
        "..#.#..",
        ".#...#.",
        "...#...",
        "...#...",
    });

    std::optional<MirrorSymmetry> symmetry = findMirrorSymmetry(shape, lines);
    ASSERT_TRUE(symmetry);
    EXPECT_EQ(symmetry->axis, MIRROR_AXIS_VERTICAL);
    EXPECT_EQ(symmetry->k, 6);
    EXPECT_EQ(symmetry->mismatch, 0);
}

UNIT_TEST(Mirror, FindDiagonal) {
    // A shape symmetric about a rising diagonal should be found symmetric about it, and a lopsided one not at all.
    Image<bool> shape = maskFromArt({
        "...##",
        "..###",
        ".###.",
        "###..",
        "##...",
    });

    std::optional<MirrorSymmetry> symmetry = findMirrorSymmetry(shape, shape);
    ASSERT_TRUE(symmetry);
    EXPECT_EQ(symmetry->axis, MIRROR_AXIS_RISING_DIAGONAL);
    EXPECT_EQ(symmetry->k, 4);

    Image<bool> lopsided = maskFromArt({
        "###..",
        "#....",
        "#..##",
        "....#",
        "#...#",
    });
    EXPECT_FALSE(findMirrorSymmetry(lopsided, lopsided));
}
