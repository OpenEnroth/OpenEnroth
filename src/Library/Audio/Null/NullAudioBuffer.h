#pragma once

#include <cassert>
#include <cstdint>

#include "Library/Audio/Interface/AudioBuffer.h"

class NullAudioBuffer : public AudioBuffer {
 public:
    NullAudioBuffer(int samples, int frequency) : _samples(samples), _frequency(frequency) {
        assert(samples > 0);
        assert(frequency > 0);
    }

    /**
     * @return                          Buffer length in microseconds, rounded up.
     */
    [[nodiscard]] int64_t lengthUs() const {
        return (_samples * int64_t(1'000'000) + _frequency - 1) / _frequency;
    }

 private:
    int _samples = 0;
    int _frequency = 0;
};
