#include "Testing/Unit/UnitTest.h"

#include "Library/PixelArt/Masks.h"

#include "MaskArt.h"

UNIT_TEST(Masks, BorderPixels) {
    // The border should be the pixels with a side on the outside, the image border counting as outside.
    Image<bool> mask = maskFromArt({
        "####.",
        "####.",
        "####.",
        "####.",
    });

    EXPECT_EQ(artFromMask(borderPixels(mask)), art({
        "####.",
        "#..#.",
        "#..#.",
        "####.",
    }));
}

UNIT_TEST(Masks, DistanceToOutside) {
    // The distance should count side steps to the nearest pixel outside, the image border being one step out.
    Image<bool> mask = maskFromArt({
        ".......",
        ".#####.",
        ".#####.",
        ".#####.",
        ".......",
    });

    Image<int> distance = distanceToOutside(mask);
    EXPECT_EQ(distance[0][0], 0);
    EXPECT_EQ(distance[1][1], 1);
    EXPECT_EQ(distance[2][1], 1);
    EXPECT_EQ(distance[2][2], 2);
    EXPECT_EQ(distance[2][3], 2);

    Image<bool> full = maskFromArt({
        "###",
        "###",
        "###",
    });
    Image<int> fullDistance = distanceToOutside(full);
    EXPECT_EQ(fullDistance[0][0], 1);
    EXPECT_EQ(fullDistance[1][1], 2);
}
