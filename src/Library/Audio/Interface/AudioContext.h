#pragma once

#include <memory>

#include "Library/Geometry/Vec.h"

class AudioBuffer;
class AudioSource;
class PcmData;

struct AudioContextOptions {
    bool disableHrtf = false; // OpenAL turns HRTF on by itself for headphones.
};

/**
 * Audio abstraction layer. A context holds the listener, and creates buffers that hold PCM data and sources that play
 * them.
 *
 * Buffers and sources must not outlive the context that created them. The context and everything it created must only
 * be used by one thread at a time.
 */
class AudioContext {
 public:
    virtual ~AudioContext() = default;

    /**
     * @param options                   Context options.
     * @return                          Newly created context that plays through the default audio device, or `nullptr`
     *                                  if there is no audio device or it didn't open.
     */
    static std::unique_ptr<AudioContext> createStandardContext(const AudioContextOptions &options);

    virtual Vec3f listenerPosition() const = 0;
    virtual void setListenerPosition(Vec3f position) = 0;

    virtual Vec3f listenerForward() const = 0;
    virtual Vec3f listenerUp() const = 0;

    /**
     * @param forward                   Direction the listener faces.
     * @param up                        Direction of the top of the listener's head.
     */
    virtual void setListenerOrientation(Vec3f forward, Vec3f up) = 0;

    /**
     * @param pcm                       PCM data to copy into the new buffer.
     * @return                          New buffer, or `nullptr` if `pcm` is empty or on error.
     */
    virtual std::shared_ptr<AudioBuffer> createBuffer(const PcmData &pcm) = 0;

    /**
     * @return                          New stopped source with an empty queue, or `nullptr` on error.
     */
    virtual std::unique_ptr<AudioSource> createSource() = 0;
};
