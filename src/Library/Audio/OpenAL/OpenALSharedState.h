#pragma once

#include <cstddef>

#include <alc.h> // NOLINT: not a C system header.

class OpenALBuffer;
class OpenALSource;

/**
 * State that an `OpenALContext` shares with its buffers and sources: the OpenAL device and context, and counts of the
 * buffers and sources that are still alive.
 */
class OpenALSharedState {
 public:
    /**
     * @param device                    Open OpenAL device, closed in the destructor.
     * @param context                   Current OpenAL context on `device`, destroyed in the destructor.
     */
    OpenALSharedState(ALCdevice *device, ALCcontext *context);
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
    ALCdevice *_device = nullptr;
    ALCcontext *_context = nullptr;
    size_t _bufferCount = 0;
    size_t _sourceCount = 0;
};
