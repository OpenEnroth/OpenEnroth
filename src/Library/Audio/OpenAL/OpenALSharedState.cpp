#include "OpenALSharedState.h"

#include <cassert>
#include <memory>
#include <utility>

OpenALSharedState::OpenALSharedState(std::unique_ptr<ALCdevice, OpenALDeviceDeleter> device,
                                     std::unique_ptr<ALCcontext, OpenALContextDeleter> context) :
    _device(std::move(device)), _context(std::move(context)) {
    assert(_device);
    assert(_context);
    assertCurrent();
}

OpenALSharedState::~OpenALSharedState() {
    assert(_sourceCount == 0); // Context should be destroyed after all of its sources and buffers.
    assert(_bufferCount == 0);
    assertCurrent();
}

void OpenALSharedState::assertCurrent() const {
    assert(alcGetCurrentContext() == _context.get());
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
