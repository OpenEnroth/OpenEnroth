#include "NullAudioSharedState.h"

#include <algorithm>
#include <cassert>
#include <utility>

NullAudioSharedState::NullAudioSharedState(std::function<int64_t()> clock) : _clock(std::move(clock)) {
    assert(_clock);

    _lastClockMs = _clock();
}

NullAudioSharedState::~NullAudioSharedState() {
    assert(_sourceCount == 0); // Context should be destroyed after all of its sources and buffers.
    assert(_bufferCount == 0);
}

int64_t NullAudioSharedState::nowMs() {
    int64_t clockMs = _clock();
    _nowMs += std::max<int64_t>(0, clockMs - _lastClockMs);
    _lastClockMs = clockMs;
    return _nowMs;
}

void NullAudioSharedState::registerSource(NullAudioSource *) {
    _sourceCount++;
}

void NullAudioSharedState::unregisterSource(NullAudioSource *) {
    assert(_sourceCount > 0);
    _sourceCount--;
}

void NullAudioSharedState::registerBuffer(NullAudioBuffer *) {
    _bufferCount++;
}

void NullAudioSharedState::unregisterBuffer(NullAudioBuffer *) {
    assert(_bufferCount > 0);
    _bufferCount--;
}
