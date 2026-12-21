#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>

class NullAudioSource;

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

 private:
    std::function<int64_t()> _clock;
    int64_t _lastClockMs = 0;
    int64_t _nowMs = 0;
    size_t _sourceCount = 0;
};
