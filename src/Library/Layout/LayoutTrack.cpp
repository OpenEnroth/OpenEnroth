#include "LayoutTrack.h"

#include <cassert>
#include <cstdint>
#include <vector>

/**
 * Gives a length to some of the tracks, in proportion to a weight, never past a track's maximum.
 *
 * @param tracks                        All tracks.
 * @param sizes                         Current size of every track, grown in place.
 * @param extra                         Length to give.
 * @param takes                         Picks the tracks that take part.
 * @param weight                        Weight of a picked track, above zero.
 * @return                              What's left of `extra`, more than zero only when every picked track is full.
 */
template<class Takes, class Weight>
static int64_t fill(std::span<const LayoutTrack> tracks, std::vector<int> &sizes, int64_t extra, Takes takes, Weight weight) {
    std::vector<size_t> open;
    for (size_t i = 0; i < tracks.size(); i++)
        if (takes(tracks[i]) && sizes[i] < tracks[i].maxSize)
            open.push_back(i);

    while (extra > 0 && !open.empty()) {
        int64_t totalWeight = 0;
        for (size_t i : open)
            totalWeight += weight(tracks[i]);

        // A track that can't take its whole share is filled to its maximum, and the rest is shared again among the
        // others.
        std::vector<size_t> full;
        for (size_t i : open)
            if (extra * weight(tracks[i]) / totalWeight >= tracks[i].maxSize - sizes[i])
                full.push_back(i);
        if (!full.empty()) {
            for (size_t i : full) {
                extra -= tracks[i].maxSize - sizes[i];
                sizes[i] = tracks[i].maxSize;
            }
            std::erase_if(open, [&](size_t i) { return sizes[i] == tracks[i].maxSize; });
            continue;
        }

        int64_t given = 0;
        for (size_t i : open) {
            int64_t share = extra * weight(tracks[i]) / totalWeight;
            sizes[i] += share;
            given += share;
        }

        // What rounding left over goes one by one to the tracks in order.
        int64_t rest = extra - given;
        for (size_t k = 0; k < open.size() && rest > 0; k++, rest--) {
            assert(sizes[open[k]] < tracks[open[k]].maxSize);
            sizes[open[k]]++;
        }
        extra = 0;
    }
    return extra;
}

std::vector<int> distributeLayoutLength(std::span<const LayoutTrack> tracks, int length) {
    std::vector<int> sizes(tracks.size());
    int64_t extra = length;
    for (size_t i = 0; i < tracks.size(); i++) {
        assert(tracks[i].minSize >= 0 && tracks[i].minSize <= tracks[i].maxSize && tracks[i].stretch >= 0);
        sizes[i] = tracks[i].minSize;
        extra -= tracks[i].minSize;
    }
    if (extra <= 0)
        return sizes;

    extra = fill(tracks, sizes, extra, [](const LayoutTrack &track) { return track.stretch > 0; },
                 [](const LayoutTrack &track) { return track.stretch; });
    fill(tracks, sizes, extra, [](const LayoutTrack &track) { return track.stretch == 0; },
         [](const LayoutTrack &) { return 1; });
    return sizes;
}
