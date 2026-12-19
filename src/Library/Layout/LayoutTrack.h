#pragma once

#include <span>
#include <vector>

#include "LayoutBox.h"

/**
 * Row or column of a layout, as the distribution of a length along one axis sees it.
 */
struct LayoutTrack {
    int minSize = 0;
    int maxSize = MAX_LAYOUT_SIZE;
    int stretch = 0;
};

/**
 * Splits a length between tracks. Every track starts at its minimum. What's left goes to the tracks with a stretch
 * above zero, in proportion to their stretch and up to their maximum, then to the other tracks in equal parts and up
 * to their maximum. Whatever none of them can take stays unused at the end.
 *
 * @param tracks                        Tracks to size, `minSize <= maxSize` for each.
 * @param length                        Length to split. When it's below the sum of the minimums, every track gets its
 *                                      minimum and the sum is longer than `length`.
 * @return                              Size of each track.
 */
[[nodiscard]] std::vector<int> distributeLayoutLength(std::span<const LayoutTrack> tracks, int length);
