#pragma once

#include <span>
#include <vector>

#include "LayoutSize.h"

/**
 * Row or column of a layout, as the distribution of a length along one axis sees it.
 */
struct LayoutTrack {
    int minSize = 0;
    int maxSize = MAX_LAYOUT_SIZE;
    int stretch = 0;
    float step = 0.0f; // The track is larger than its minimum by a multiple of this, rounded down, for art that grows in pieces. Any size is fine when it's 0.

    [[nodiscard]] friend bool operator==(const LayoutTrack &l, const LayoutTrack &r) = default;
};

/**
 * Splits a length between tracks:
 * * The tracks with a stretch above zero share what the others leave at their minimums, in proportion to their stretch,
 *   as with Qt's stretch factors or `fr` in CSS.
 * * A track that would go past one of its limits gets that limit, and the others share the rest.
 * * When every stretching track is at its maximum, the other tracks grow in equal parts, up to their maximums.
 * * A track with a step takes whole steps.
 * * Pixels that don't divide evenly go to the first tracks that have room, one each. What no track can take stays
 *   unused at the end.
 *
 * @param tracks                        Tracks to size, `0 <= minSize <= maxSize <= MAX_LAYOUT_SIZE` for each. At most
 *                                      one has a step.
 * @param length                        Length to split, at most `MAX_LAYOUT_SIZE`. When it's below the sum of the
 *                                      minimums, every track gets its minimum and the sum is longer than `length`.
 * @return                              Size of each track.
 */
[[nodiscard]] std::vector<int> distributeLayoutLength(std::span<const LayoutTrack> tracks, int length);
