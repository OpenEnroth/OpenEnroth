#pragma once

#include <cmath>
#include <numbers>

/**
 * @param value                         Value to round.
 * @return                              `value` rounded to the nearest integer, halves to the even one, so that `2.5`
 *                                      rounds to `2` and `3.5` to `4`.
 */
[[nodiscard]] inline int roundHalfEven(double value) {
    return static_cast<int>(std::nearbyint(value));
}

[[nodiscard]] inline int floorToInt(double value) {
    return static_cast<int>(std::floor(value));
}

[[nodiscard]] inline int ceilToInt(double value) {
    return static_cast<int>(std::ceil(value));
}

/**
 * @param value                         Dividend.
 * @param divisor                       Divisor.
 * @return                              Remainder of floored division, with the sign of `divisor`.
 */
[[nodiscard]] inline double floorMod(double value, double divisor) {
    double result = std::fmod(value, divisor);
    if (result == 0)
        return std::copysign(0.0, divisor);
    if ((result < 0) != (divisor < 0))
        result += divisor;
    return result;
}

[[nodiscard]] inline double toDegrees(double radians) {
    return radians * (180.0 / std::numbers::pi);
}

[[nodiscard]] inline double toRadians(double degrees) {
    return degrees * (std::numbers::pi / 180.0);
}
