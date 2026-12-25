#include "LayoutTrack.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

/**
 * Splits a length between the tracks with a stretch, in proportion to it and within the limits of each track.
 *
 * @param tracks                        All tracks.
 * @param length                        Length to split. Negative when the other tracks need more than there is.
 * @param sizes                         Sizes of all tracks, set in place for the ones with a stretch.
 * @return                              What's left of `length`: above zero when every one of them is at its maximum,
 *                                      below zero when every one is at its minimum.
 */
static int64_t shareByStretch(std::span<const LayoutTrack> tracks, int64_t length, std::vector<int> &sizes) {
    std::vector<size_t> open;
    for (size_t i = 0; i < tracks.size(); i++)
        if (tracks[i].stretch > 0)
            open.push_back(i);

    while (!open.empty()) {
        int64_t totalStretch = 0;
        for (size_t i : open)
            totalStretch += tracks[i].stretch;

        // How far a share is outside the limits of its track, times the total stretch to stay in integers.
        auto violation = [&](size_t i) {
            int64_t share = length * tracks[i].stretch;
            return std::clamp(share, tracks[i].minSize * totalStretch, tracks[i].maxSize * totalStretch) - share;
        };

        int64_t totalViolation = 0;
        bool isViolated = false;
        for (size_t i : open) {
            totalViolation += violation(i);
            isViolated |= violation(i) != 0;
        }

        if (!isViolated) {
            int64_t rest = length;
            for (size_t i : open) {
                sizes[i] = static_cast<int>(length * tracks[i].stretch / totalStretch);
                rest -= sizes[i];
            }
            for (size_t i : open) {
                if (rest > 0 && sizes[i] < tracks[i].maxSize) {
                    sizes[i]++;
                    rest--;
                }
            }
            assert(rest == 0);
            return 0;
        }

        // Fixing the minimums makes the other shares smaller, and fixing the maximums makes them larger. So only the
        // side that's off by more is fixed, because the other one can come back into its limits.
        int64_t fixed = 0;
        std::vector<size_t> stillOpen;
        for (size_t i : open) {
            int64_t v = violation(i);
            if ((v > 0 && totalViolation >= 0) || (v < 0 && totalViolation <= 0)) {
                sizes[i] = v > 0 ? tracks[i].minSize : tracks[i].maxSize;
                fixed += sizes[i];
            } else {
                stillOpen.push_back(i);
            }
        }
        length -= fixed;
        open.swap(stillOpen);
    }
    return length;
}

/**
 * Makes the tracks without a stretch larger by equal parts of a length, each up to its maximum.
 *
 * @param tracks                        All tracks.
 * @param length                        Length to share.
 * @param sizes                         Sizes of all tracks, grown in place for the ones without a stretch.
 */
static void shareEqually(std::span<const LayoutTrack> tracks, int64_t length, std::vector<int> &sizes) {
    while (length > 0) {
        std::vector<size_t> open;
        for (size_t i = 0; i < tracks.size(); i++)
            if (tracks[i].stretch == 0 && sizes[i] < tracks[i].maxSize)
                open.push_back(i);
        if (open.empty())
            return;

        int64_t count = open.size();
        int64_t part = length / count;
        int64_t rest = length % count;
        for (size_t i : open) {
            int64_t given = std::min<int64_t>(part + (rest-- > 0 ? 1 : 0), tracks[i].maxSize - sizes[i]);
            sizes[i] += static_cast<int>(given);
            length -= given;
        }
    }
}

/**
 * Splits a length between tracks as `distributeLayoutLength()` does, but without regard to their steps.
 *
 * @param tracks                        See `distributeLayoutLength()`.
 * @param length                        See `distributeLayoutLength()`.
 * @return                              The sizes of the tracks.
 */
static std::vector<int> distributeSmoothly(std::span<const LayoutTrack> tracks, int length) {
    std::vector<int> sizes(tracks.size());
    int64_t rest = length;
    for (size_t i = 0; i < tracks.size(); i++) {
        assert(tracks[i].minSize >= 0 && tracks[i].minSize <= tracks[i].maxSize && tracks[i].stretch >= 0 && tracks[i].step >= 0.0f);
        if (tracks[i].stretch == 0) {
            sizes[i] = tracks[i].minSize;
            rest -= sizes[i];
        }
    }
    shareEqually(tracks, shareByStretch(tracks, rest, sizes), sizes);
    return sizes;
}

/**
 * @param length                        How much larger than its minimum a track is.
 * @param step                          The track's step.
 * @return                              What is left of the length after the whole steps in it.
 */
static int partOfStep(int length, float step) {
    double steps = std::ceil((length + 1.0) / step) - 1.0; // The most steps whose sum rounds down to `length` or less.
    return length - static_cast<int>(steps * step);
}

std::vector<int> distributeLayoutLength(std::span<const LayoutTrack> tracks, int length) {
    std::vector<LayoutTrack> open(tracks.begin(), tracks.end());
    while (true) {
        std::vector<int> sizes = distributeSmoothly(open, length);
        bool fits = true;
        for (size_t i = 0; i < open.size() && fits; i++) {
            int extra = open[i].step > 0.0f ? partOfStep(sizes[i] - open[i].minSize, open[i].step) : 0;
            if (extra != 0) {
                open[i] = {.minSize = sizes[i] - extra, .maxSize = sizes[i] - extra};
                fits = false;
            }
        }
        if (fits)
            return sizes;
    }
}
