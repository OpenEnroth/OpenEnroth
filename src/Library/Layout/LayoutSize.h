#pragma once

/**
 * Maximum of a width or height that can grow without limit. Nothing in a layout is larger. It's far enough below the
 * largest `int` that a hundred of them add up without overflowing.
 */
inline constexpr int MAX_LAYOUT_SIZE = 1 << 24;
