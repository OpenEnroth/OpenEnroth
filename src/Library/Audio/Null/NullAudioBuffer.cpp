#include "NullAudioBuffer.h"

#include <cassert>

#include "NullAudioSharedState.h"

NullAudioBuffer::NullAudioBuffer(NullAudioSharedState *state, int samples, int frequency) : _state(state), _samples(samples), _frequency(frequency) {
    assert(state);
    assert(samples > 0);
    assert(frequency > 0);

    _state->registerBuffer(this);
}

NullAudioBuffer::~NullAudioBuffer() {
    _state->unregisterBuffer(this);
}
