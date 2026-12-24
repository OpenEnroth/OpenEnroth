#include "OpenALBuffer.h"

#include <cassert>

#include "OpenALErrors.h"
#include "OpenALSharedState.h"

OpenALBuffer::OpenALBuffer(OpenALSharedState *state, ALuint id) : _state(state), _id(id) {
    assert(state);
    assert(id != 0);

    _state->registerBuffer(this);
}

OpenALBuffer::~OpenALBuffer() {
    _state->assertCurrent();
    alDeleteBuffers(1, &_id);
    checkOpenALError("alDeleteBuffers");
    _state->unregisterBuffer(this);
}
