#pragma once

#include <cstddef>
#include <memory>

#include <alc.h> // NOLINT: not a C system header.

#include "OpenALDeleters.h"

class OpenALBuffer;
class OpenALSource;

/**
 * State that an `OpenALContext` shares with its buffers and sources: the OpenAL device and context, and counts of the
 * buffers and sources that are still alive.
 */
class OpenALSharedState {
 public:
    /**
     * @param device                    Open OpenAL device.
     * @param context                   Current OpenAL context on `device`.
     */
    OpenALSharedState(std::unique_ptr<ALCdevice, OpenALDeviceDeleter> device,
                      std::unique_ptr<ALCcontext, OpenALContextDeleter> context);
    ~OpenALSharedState();

    /**
     * Asserts that `al*` functions called now go to this context.
     */
    void assertCurrent() const;

    void registerBuffer(OpenALBuffer *buffer);
    void unregisterBuffer(OpenALBuffer *buffer);

    void registerSource(OpenALSource *source);
    void unregisterSource(OpenALSource *source);

 private:
    std::unique_ptr<ALCdevice, OpenALDeviceDeleter> _device; // Must be closed after the context is destroyed.
    std::unique_ptr<ALCcontext, OpenALContextDeleter> _context;
    size_t _bufferCount = 0;
    size_t _sourceCount = 0;
};
