#include "OpenALSharedState.h"

#include <cassert>

#include "OpenALErrors.h"

OpenALSharedState::OpenALSharedState(ALCdevice *device, ALCcontext *context) : _device(device), _context(context) {
    assert(device);
    assert(context);
    assertCurrent();
}

OpenALSharedState::~OpenALSharedState() {
    assert(_sourceCount == 0); // Context should be destroyed after all of its sources and buffers.
    assert(_bufferCount == 0);
    assertCurrent();

    alcMakeContextCurrent(nullptr);
    alcDestroyContext(_context);
    checkOpenALDeviceError(_device, "alcDestroyContext");
    if (alcCloseDevice(_device) != ALC_TRUE)
        checkOpenALDeviceError(_device, "alcCloseDevice");
}

void OpenALSharedState::assertCurrent() const {
    assert(alcGetCurrentContext() == _context);
}

void OpenALSharedState::registerBuffer(OpenALBuffer *) {
    _bufferCount++;
}

void OpenALSharedState::unregisterBuffer(OpenALBuffer *) {
    assert(_bufferCount > 0);
    _bufferCount--;
}

void OpenALSharedState::registerSource(OpenALSource *) {
    _sourceCount++;
}

void OpenALSharedState::unregisterSource(OpenALSource *) {
    assert(_sourceCount > 0);
    _sourceCount--;
}
