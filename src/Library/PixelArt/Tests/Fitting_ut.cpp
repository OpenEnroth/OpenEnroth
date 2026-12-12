#include <cmath>
#include <numbers>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/PixelArt/Fitting.h"

UNIT_TEST(Fitting, LineThroughPoints) {
    // Points on a line should give that line back, with no residual.
    std::vector<Vec2d> points = {{0, 1}, {2, 2}, {4, 3}, {6, 4}};
    LineFit fit = fitLine(points);

    EXPECT_NEAR(fit.center.x, 3, 1e-12);
    EXPECT_NEAR(fit.center.y, 2.5, 1e-12);
    EXPECT_NEAR(std::hypot(fit.direction.x, fit.direction.y), 1, 1e-12);
    EXPECT_NEAR(fit.direction.x * 1 - fit.direction.y * 2, 0, 1e-12); // Parallel to (2, 1).
    EXPECT_NEAR(fit.residual, 0, 1e-12);
}

UNIT_TEST(Fitting, LineResidual) {
    // A zigzag around a horizontal line should report the largest distance from it.
    std::vector<Vec2d> points = {{0, 0}, {1, 1}, {2, 0}, {3, 1}, {4, 0}};
    LineFit fit = fitLine(points);

    EXPECT_NEAR(fit.center.y, 0.4, 1e-12);
    EXPECT_NEAR(std::abs(fit.direction.x), 1, 1e-12);
    EXPECT_NEAR(fit.residual, 0.6, 1e-12);
}

UNIT_TEST(Fitting, Circle) {
    // Points on a circle should give that circle back.
    std::vector<Vec2d> points;
    for (int i = 0; i < 7; i++) {
        double a = 0.3 + i * 0.5;
        points.emplace_back(3.5 + 5 * std::cos(a), -2 + 5 * std::sin(a));
    }
    CircleFit fit = fitCircle(points);

    EXPECT_NEAR(fit.center.x, 3.5, 1e-9);
    EXPECT_NEAR(fit.center.y, -2, 1e-9);
    EXPECT_NEAR(fit.radius, 5, 1e-9);
    EXPECT_NEAR(fit.rms, 0, 1e-9);
}

UNIT_TEST(Fitting, CircleThroughSquareCorners) {
    // The corners of a square should give its circumcircle.
    std::vector<Vec2d> points = {{0, 0}, {2, 0}, {2, 2}, {0, 2}};
    CircleFit fit = fitCircle(points);

    EXPECT_NEAR(fit.center.x, 1, 1e-12);
    EXPECT_NEAR(fit.center.y, 1, 1e-12);
    EXPECT_NEAR(fit.radius, std::numbers::sqrt2, 1e-12);
}
