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
 * Splits a length between tracks. The tracks with a stretch above zero divide all of it that the others leave at their
 * minimums, in proportion to their stretch, as with Qt's stretch factors or `fr` in CSS. So tracks with the same
 * stretch have the same size, unless that's outside the limits of one of them. Such a track gets the limit, and the
 * others divide the rest. What's left when every stretching track is at its maximum goes to the other tracks in equal
 * parts, up to their maximum, and what none of them can take stays unused at the end. What a track with steps can't use
 * for a whole step goes to the others in the same way. What doesn't divide evenly goes to the first tracks that have
 * room, one each.
 *
 * @param tracks                        Tracks to size, `0 <= minSize <= maxSize <= MAX_LAYOUT_SIZE` for each. At most
 *                                      one has a step.
 * @param length                        Length to split, at most `MAX_LAYOUT_SIZE`. When it's below the sum of the
 *                                      minimums, every track gets its minimum and the sum is longer than `length`.
 * @return                              Size of each track.
 */
[[nodiscard]] std::vector<int> distributeLayoutLength(std::span<const LayoutTrack> tracks, int length);
