#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/PixelArt/Chains.h"

#include "MaskArt.h"

UNIT_TEST(Chains, Junction) {
    // A T should split into its three arms, each from the junction or an end to the next one.
    Image<bool> mask = maskFromArt({
        "#####",
        "..#..",
        "..#..",
    });

    std::vector<PixelChain> chains = pixelChains(mask);
    ASSERT_EQ(chains.size(), 3);
    EXPECT_EQ(chains[0].pixels, std::vector<Pointi>({{0, 0}, {1, 0}, {2, 0}}));
    EXPECT_EQ(chains[1].pixels, std::vector<Pointi>({{2, 0}, {3, 0}, {4, 0}}));
    EXPECT_EQ(chains[2].pixels, std::vector<Pointi>({{2, 0}, {2, 1}, {2, 2}}));
    for (const PixelChain &chain : chains)
        EXPECT_FALSE(chain.closed);
}

UNIT_TEST(Chains, Loop) {
    // A ring should come out as one closed chain that repeats its first pixel at the end.
    Image<bool> mask = maskFromArt({
        ".##.",
        "#..#",
        "#..#",
        ".##.",
    });

    std::vector<PixelChain> chains = pixelChains(mask);
    ASSERT_EQ(chains.size(), 1);
    EXPECT_TRUE(chains[0].closed);
    EXPECT_EQ(chains[0].pixels, std::vector<Pointi>({{1, 0}, {2, 0}, {3, 1}, {3, 2}, {2, 3}, {1, 3}, {0, 2}, {0, 1}, {1, 0}}));
}

UNIT_TEST(Chains, CornerIsNotAShortcut) {
    // Two pixels touching at a corner should not be neighbors when a pixel between them is set, so an L is one chain
    // and not a triangle.
    Image<bool> mask = maskFromArt({
        "##.",
        ".##",
    });

    std::vector<PixelChain> chains = pixelChains(mask);
    ASSERT_EQ(chains.size(), 1);
    EXPECT_EQ(chains[0].pixels, std::vector<Pointi>({{0, 0}, {1, 0}, {1, 1}, {2, 1}}));
}

UNIT_TEST(Chains, LonePixel) {
    // A pixel with no neighbors should be a chain of its own.
    Image<bool> mask = maskFromArt({
        "...",
        ".#.",
        "...",
    });

    std::vector<PixelChain> chains = pixelChains(mask);
    ASSERT_EQ(chains.size(), 1);
    EXPECT_EQ(chains[0].pixels, std::vector<Pointi>({{1, 1}}));
    EXPECT_FALSE(chains[0].closed);
}
