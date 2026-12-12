#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/PixelArt/DouglasPeucker.h"

UNIT_TEST(DouglasPeucker, Corner) {
    // A noisy L should keep its ends and its corner, and drop the noise.
    std::vector<Vec2d> points = {{0, 0}, {1, 0.1}, {2, -0.1}, {3, 0}, {3, 1}, {3.1, 2}, {3, 3}};
    EXPECT_EQ(douglasPeucker(points, 0.5), std::vector<int>({0, 3, 6}));
    EXPECT_EQ(douglasPeucker(points, 0.01), std::vector<int>({0, 1, 2, 3, 4, 5, 6}));
}

UNIT_TEST(DouglasPeucker, StraightLine) {
    // Points on a line should reduce to its ends, and a single point should stay.
    std::vector<Vec2d> points = {{0, 0}, {1, 2}, {2, 4}, {3, 6}};
    EXPECT_EQ(douglasPeucker(points, 0.01), std::vector<int>({0, 3}));
    EXPECT_EQ(douglasPeucker(std::vector<Vec2d>({{5, 5}}), 0.5), std::vector<int>({0}));
}

UNIT_TEST(DouglasPeucker, Loop) {
    // The outline of a square should reduce to its four corners, in order along the loop.
    std::vector<Vec2d> points = {{0, 0}, {1, 0}, {2, 0}, {2, 1}, {2, 2}, {1, 2}, {0, 2}, {0, 1}};
    EXPECT_EQ(douglasPeuckerLoop(points, 0.5), std::vector<int>({0, 2, 4, 6}));
}
