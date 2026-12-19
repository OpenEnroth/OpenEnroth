#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/Layout/LayoutTrack.h"

UNIT_TEST(LayoutTrack, BelowMinimum) {
    // A length below the sum of the minimums should leave every track at its minimum.
    std::vector<LayoutTrack> tracks = {{.minSize = 10}, {.minSize = 20, .stretch = 1}};
    EXPECT_EQ(distributeLayoutLength(tracks, 5), std::vector<int>({10, 20}));
}

UNIT_TEST(LayoutTrack, Stretch) {
    // The space above the minimums should go to the tracks with a stretch, in proportion to it.
    std::vector<LayoutTrack> tracks = {{.minSize = 10, .stretch = 1}, {.stretch = 3}, {.minSize = 5}};
    EXPECT_EQ(distributeLayoutLength(tracks, 115), std::vector<int>({35, 75, 5}));
}

UNIT_TEST(LayoutTrack, StretchUpToMaximum) {
    // A stretching track should stop at its maximum, and what it can't take should go to the other stretching tracks
    // first, then to the tracks with no stretch.
    std::vector<LayoutTrack> tracks = {{.maxSize = 10, .stretch = 5}, {.stretch = 1}, {}};
    EXPECT_EQ(distributeLayoutLength(tracks, 100), std::vector<int>({10, 90, 0}));

    tracks = {{.maxSize = 10, .stretch = 5}, {.maxSize = 20, .stretch = 1}, {}, {}};
    EXPECT_EQ(distributeLayoutLength(tracks, 100), std::vector<int>({10, 20, 35, 35}));
}

UNIT_TEST(LayoutTrack, Rounding) {
    // What doesn't split evenly should go to the first tracks, one each, so that the sizes add up to the length.
    std::vector<LayoutTrack> tracks = {{.stretch = 1}, {.stretch = 1}, {.stretch = 1}};
    EXPECT_EQ(distributeLayoutLength(tracks, 11), std::vector<int>({4, 4, 3}));
}

UNIT_TEST(LayoutTrack, Unused) {
    // When every track is at its maximum the rest of the length should stay unused.
    std::vector<LayoutTrack> tracks = {{.maxSize = 10}, {.maxSize = 15, .stretch = 1}};
    EXPECT_EQ(distributeLayoutLength(tracks, 100), std::vector<int>({10, 15}));
}

UNIT_TEST(LayoutTrack, NoTracks) {
    // Splitting a length between no tracks should give nothing.
    EXPECT_TRUE(distributeLayoutLength({}, 100).empty());
}
