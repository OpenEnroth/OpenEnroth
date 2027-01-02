#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/Layout/LayoutTrack.h"

UNIT_TEST(LayoutTrack, BelowMinimum) {
    // A length below the sum of the minimums should leave every track at its minimum.
    std::vector<LayoutTrack> tracks = {{.minSize = 10}, {.minSize = 20, .stretch = 1}};
    EXPECT_EQ(distributeLayoutLength(tracks, 5), std::vector<int>({10, 20}));
}

UNIT_TEST(LayoutTrack, Stretch) {
    // The tracks with a stretch should divide what the others leave in proportion to it, whatever their minimums.
    std::vector<LayoutTrack> tracks = {{.minSize = 10, .stretch = 1}, {.stretch = 3}, {.minSize = 5}};
    EXPECT_EQ(distributeLayoutLength(tracks, 125), std::vector<int>({30, 90, 5}));

    tracks = {{.minSize = 60, .stretch = 1}, {.minSize = 120, .stretch = 1}};
    EXPECT_EQ(distributeLayoutLength(tracks, 420), std::vector<int>({210, 210}));
}

UNIT_TEST(LayoutTrack, StretchDownToMinimum) {
    // A track whose share is too small should get its minimum, and the others should divide the rest.
    std::vector<LayoutTrack> tracks = {{.minSize = 10, .stretch = 1}, {.minSize = 50, .stretch = 1}, {.stretch = 2}};
    EXPECT_EQ(distributeLayoutLength(tracks, 110), std::vector<int>({20, 50, 40}));
}

UNIT_TEST(LayoutTrack, StretchBetweenLimits) {
    // When some shares are too small and others too large, only the ones that stay so should get their limits.
    std::vector<LayoutTrack> tracks = {{.minSize = 70, .stretch = 1}, {.maxSize = 30, .stretch = 1}, {.stretch = 1}};
    EXPECT_EQ(distributeLayoutLength(tracks, 120), std::vector<int>({70, 25, 25}));

    tracks = {{.minSize = 45, .stretch = 1}, {.maxSize = 10, .stretch = 1}, {.stretch = 1}};
    EXPECT_EQ(distributeLayoutLength(tracks, 120), std::vector<int>({55, 10, 55}));
}

UNIT_TEST(LayoutTrack, StretchUpToMaximum) {
    // A stretching track should stop at its maximum, and what it can't take should go to the other stretching tracks
    // first, then to the tracks with no stretch.
    std::vector<LayoutTrack> tracks = {{.maxSize = 10, .stretch = 5}, {.stretch = 1}, {}};
    EXPECT_EQ(distributeLayoutLength(tracks, 100), std::vector<int>({10, 90, 0}));

    tracks = {{.maxSize = 10, .stretch = 5}, {.maxSize = 20, .stretch = 1}, {}, {}};
    EXPECT_EQ(distributeLayoutLength(tracks, 100), std::vector<int>({10, 20, 35, 35}));
}

UNIT_TEST(LayoutTrack, NoStretch) {
    // Tracks with no stretch should grow by equal parts, and what one can't take should go to the others.
    std::vector<LayoutTrack> tracks = {{.minSize = 20}, {.maxSize = 10}, {}};
    EXPECT_EQ(distributeLayoutLength(tracks, 103), std::vector<int>({57, 10, 36}));

    tracks = {{}, {.maxSize = 1}, {}};
    EXPECT_EQ(distributeLayoutLength(tracks, 5), std::vector<int>({2, 1, 2}));
}

UNIT_TEST(LayoutTrack, Steps) {
    // A track with steps should grow by whole steps up to its maximum, and leave the rest to the other tracks.
    std::vector<LayoutTrack> tracks = {{.minSize = 130, .maxSize = 350, .stretch = 1, .step = 55}, {.minSize = 20, .maxSize = 20}, {}};
    EXPECT_EQ(distributeLayoutLength(tracks, 204), std::vector<int>({130, 20, 54}));
    EXPECT_EQ(distributeLayoutLength(tracks, 205), std::vector<int>({185, 20, 0}));
    EXPECT_EQ(distributeLayoutLength(tracks, 500), std::vector<int>({350, 20, 130}));
}

UNIT_TEST(LayoutTrack, StepsRest) {
    // What a track can't use for a whole step should go to the other stretching tracks first, then to the rest.
    std::vector<LayoutTrack> tracks = {{.stretch = 1, .step = 55}, {.stretch = 1}, {}};
    EXPECT_EQ(distributeLayoutLength(tracks, 200), std::vector<int>({55, 145, 0}));

    tracks = {{.stretch = 1, .step = 55}, {.maxSize = 50, .stretch = 1}, {}};
    EXPECT_EQ(distributeLayoutLength(tracks, 200), std::vector<int>({110, 50, 40}));

    tracks = {{.step = 55}, {}};
    EXPECT_EQ(distributeLayoutLength(tracks, 200), std::vector<int>({55, 145}));
}

UNIT_TEST(LayoutTrack, FractionalSteps) {
    // The sum of steps that aren't whole numbers should be rounded down, not each of them.
    std::vector<LayoutTrack> tracks = {{.minSize = 10, .stretch = 1, .step = 68.75f}, {}};
    EXPECT_EQ(distributeLayoutLength(tracks, 146), std::vector<int>({78, 68}));
    EXPECT_EQ(distributeLayoutLength(tracks, 147), std::vector<int>({147, 0}));
    EXPECT_EQ(distributeLayoutLength(tracks, 285), std::vector<int>({285, 0}));
}

UNIT_TEST(LayoutTrack, Rounding) {
    // What doesn't split evenly should go to the first tracks that have room, one each, so that the sizes add up to the
    // length.
    std::vector<LayoutTrack> tracks = {{.stretch = 1}, {.stretch = 1}, {.stretch = 1}};
    EXPECT_EQ(distributeLayoutLength(tracks, 11), std::vector<int>({4, 4, 3}));

    tracks = {{.maxSize = 3, .stretch = 2}, {.stretch = 1}, {.stretch = 1}};
    EXPECT_EQ(distributeLayoutLength(tracks, 6), std::vector<int>({3, 2, 1}));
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
