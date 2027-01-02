#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>

class NullAudioBuffer;
class NullAudioSource;

/**
 * State that a `NullAudioContext` shares with its buffers and sources: the context time, and counts of the buffers and
 * sources that are still alive.
 */
class NullAudioSharedState {
 public:
    explicit NullAudioSharedState(std::function<int64_t()> clock);
    ~NullAudioSharedState();

    /**
     * @return                          Context time in milliseconds. It follows the clock, and stands still while the
     *                                  clock goes back.
     */
    int64_t nowMs();

    void registerSource(NullAudioSource *source);
    void unregisterSource(NullAudioSource *source);

    void registerBuffer(NullAudioBuffer *buffer);
    void unregisterBuffer(NullAudioBuffer *buffer);

 private:
    std::function<int64_t()> _clock;
    int64_t _lastClockMs = 0;
    int64_t _nowMs = 0;
    size_t _sourceCount = 0;
    size_t _bufferCount = 0;
};
