#include <algorithm>
#include <cstdlib>
#include <numeric>
#include <optional>
#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/PixelArt/Slopes.h"

UNIT_TEST(Slopes, RegularSlopes) {
    // The regular slopes should be the 32 directions with parts up to 3 and no common divisor, sorted.
    std::span<const Pointi> slopes = regularSlopes();
    EXPECT_EQ(slopes.size(), 32);
    EXPECT_TRUE(std::ranges::is_sorted(slopes, std::less(), [](Pointi p) { return std::pair(p.x, p.y); }));
    for (Pointi p : slopes)
        EXPECT_EQ(std::gcd(std::abs(p.x), std::abs(p.y)), 1);
    EXPECT_TRUE(std::ranges::contains(slopes, Pointi(3, -2)));
    EXPECT_FALSE(std::ranges::contains(slopes, Pointi(2, 2)));
}

UNIT_TEST(Slopes, Snap) {
    // A direction should snap to the closest regular slope, and only within the tolerance.
    SlopeSnap snap = snapToSlope({10, 4.9});
    EXPECT_EQ(snap.slope, Pointi(2, 1));
    EXPECT_TRUE(snap.snapped);

    snap = snapToSlope({-1, -0.8});
    EXPECT_EQ(snap.slope, Pointi(-3, -2));
    EXPECT_TRUE(snap.snapped);

    // Halfway between (1, 0) and (3, 1), 9.2 degrees from each.
    snap = snapToSlope({1, 0.1622});
    EXPECT_FALSE(snap.snapped);
    EXPECT_TRUE(snapToSlope({1, 0.1622}, 10).snapped);
}

UNIT_TEST(Slopes, PlacementClosesWithExactSlopes) {
    // A triangle should land on whole pixels near its ideal vertices, every edge a whole multiple of its slope.
    std::vector<Vec2d> ideal = {{0.2, -0.1}, {6.2, 0.1}, {6.1, 3.2}};
    std::vector<SlopeSnap> edges = {{{1, 0}, true}, {{0, 1}, true}, {{-2, -1}, true}};

    std::optional<std::vector<Pointi>> placed = placeOnSlopes(ideal, edges);
    ASSERT_TRUE(placed);
    EXPECT_EQ(*placed, std::vector<Pointi>({{0, 0}, {6, 0}, {6, 3}}));
}

UNIT_TEST(Slopes, PlacementOfAnEdgeOffSlope) {
    // An edge that isn't snapped should run straight to the pixel nearest its ideal end, off its slope.
    std::vector<Vec2d> ideal = {{0, 0}, {5, 0}, {1.9, 2.1}};
    std::vector<SlopeSnap> edges = {{{1, 0}, true}, {{-1, 1}, false}, {{-1, -1}, true}};

    std::optional<std::vector<Pointi>> placed = placeOnSlopes(ideal, edges);
    ASSERT_TRUE(placed);
    EXPECT_EQ(*placed, std::vector<Pointi>({{0, 0}, {5, 0}, {2, 2}}));
}

UNIT_TEST(Slopes, PlacementThatCantClose) {
    // Placement should fail for edges that all run the same way, as they can't close a polygon.
    std::vector<Vec2d> ideal = {{0, 0}, {3, 0}, {3, 3}, {0, 3}};
    std::vector<SlopeSnap> edges = {{{1, 0}, true}, {{1, 0}, true}, {{1, 0}, true}, {{1, 0}, true}};

    EXPECT_FALSE(placeOnSlopes(ideal, edges));
}
