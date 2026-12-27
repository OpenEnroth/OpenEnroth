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
 * @param[out] sizes                    Sizes of all tracks, set for the ones with a stretch.
 * @return                              What's left of `length`. It's above zero when every one of them is at its
 *                                      maximum, below zero when every one is at its minimum.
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
 * Splits a length between tracks as `distributeLayoutLength()` does, but without regard to their steps.
 *
 * @param tracks                        See `distributeLayoutLength()`.
 * @param length                        See `distributeLayoutLength()`.
 * @return                              The sizes of the tracks.
 */
static std::vector<int> distributeSmoothly(std::span<const LayoutTrack> tracks, int length) {
    std::vector<int> sizes(tracks.size());
    std::vector<LayoutTrack> growth(tracks.size()); // What the tracks without a stretch can take above their minimums.
    int64_t rest = length;
    for (size_t i = 0; i < tracks.size(); i++) {
        if (tracks[i].stretch == 0) {
            sizes[i] = tracks[i].minSize;
            growth[i] = {.maxSize = tracks[i].maxSize - tracks[i].minSize, .stretch = 1};
            rest -= sizes[i];
        }
    }
    rest = shareByStretch(tracks, rest, sizes);
    if (rest > 0) {
        std::vector<int> grown(tracks.size());
        shareByStretch(growth, rest, grown);
        for (size_t i = 0; i < tracks.size(); i++)
            sizes[i] += grown[i];
    }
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
    assert(length <= MAX_LAYOUT_SIZE);
    assert(std::ranges::all_of(tracks, [](const LayoutTrack &track) {
        return track.minSize >= 0 && track.minSize <= track.maxSize && track.maxSize <= MAX_LAYOUT_SIZE && track.stretch >= 0 && track.step >= 0.0f;
    }));
    auto hasStep = [](const LayoutTrack &track) { return track.step > 0.0f; };
    assert(std::ranges::count_if(tracks, hasStep) <= 1);

    std::vector<int> sizes = distributeSmoothly(tracks, length);
    size_t i = std::ranges::find_if(tracks, hasStep) - tracks.begin();
    if (i == tracks.size())
        return sizes;

    int size = sizes[i] - partOfStep(sizes[i] - tracks[i].minSize, tracks[i].step);
    if (size == sizes[i])
        return sizes;

    std::vector<LayoutTrack> others(tracks.begin(), tracks.end());
    others[i] = {.minSize = size, .maxSize = size};
    return distributeSmoothly(others, length);
}
