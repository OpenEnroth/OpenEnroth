#pragma once

#include <al.h> // NOLINT: not a C system header.

#include "Library/Audio/Interface/AudioBuffer.h"

class OpenALSharedState;

class OpenALBuffer : public AudioBuffer {
 public:
    /**
     * @param state                     Shared state of the context the buffer belongs to.
     * @param id                        OpenAL buffer, deleted in the destructor.
     */
    OpenALBuffer(OpenALSharedState *state, ALuint id);
    virtual ~OpenALBuffer();

    [[nodiscard]] ALuint id() const {
        return _id;
    }

 private:
    OpenALSharedState *_state = nullptr;
    ALuint _id = 0;
};
