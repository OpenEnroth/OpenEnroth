#pragma once

#include <cstdint>

#include "Library/Audio/Interface/AudioBuffer.h"

class NullAudioSharedState;

class NullAudioBuffer : public AudioBuffer {
 public:
    NullAudioBuffer(NullAudioSharedState *state, int samples, int frequency);
    virtual ~NullAudioBuffer();

    /**
     * @return                          Buffer length in microseconds, rounded up.
     */
    [[nodiscard]] int64_t lengthUs() const {
        return (_samples * int64_t(1'000'000) + _frequency - 1) / _frequency;
    }

 private:
    NullAudioSharedState *_state = nullptr;
    int _samples = 0;
    int _frequency = 0;
};
