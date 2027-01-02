#pragma once

#include <limits>

/**
 * How a sound gets quieter with distance. It plays at its full volume up to the reference distance, and past it the
 * volume is multiplied by
 *
 * `referenceDistance / (referenceDistance + rolloffFactor * (distance - referenceDistance))`.
 */
struct AudioAttenuation {
    float referenceDistance = 1;
    float maxDistance = std::numeric_limits<float>::max(); // The sound gets no quieter past this.
    float rolloffFactor = 1;

    friend bool operator==(const AudioAttenuation &l, const AudioAttenuation &r) = default;
};
