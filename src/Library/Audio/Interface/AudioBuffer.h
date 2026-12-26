#pragma once

/**
 * Opaque handle to PCM data uploaded into an `AudioContext`.
 *
 * @see AudioContext::createBuffer
 */
class AudioBuffer {
 public:
    virtual ~AudioBuffer() = default;
};
