#pragma once

#include <memory>

#include "Library/Geometry/Vec.h"

#include "AudioAttenuation.h"
#include "AudioEnums.h"

class AudioBuffer;

/**
 * Sound source in an `AudioContext` that plays the buffers queued on it one after another.
 *
 * A new source is stopped at the origin, at full volume, not relative and not looping.
 *
 * State transitions:
 * - `play()` plays the buffers that haven't played yet. It resumes a paused source, and does nothing on a playing one
 *   or when there is nothing left to play.
 * - `pause()` pauses a playing source and does nothing otherwise.
 * - `stop()` stops a playing or paused source.
 * - A source that isn't looping stops by itself after its last buffer.
 * - Losing the audio device stops the sources that are playing. After that `play()` leaves a source stopped, and new
 *   buffers can count as played right away.
 *
 * A buffer counts as played once playback has gone past its end, and once a source stops, every buffer queued before
 * that counts as played, and won't play again. Buffers on a looping source never count as played.
 *
 * Only mono buffers are positioned and attenuated.
 */
class AudioSource {
 public:
    virtual ~AudioSource() = default;

    /**
     * @return                          Source position, in world coordinates, or relative to the listener if
     *                                  `isRelative()` is set.
     */
    virtual Vec3f position() const = 0;
    virtual void setPosition(Vec3f position) = 0;

    /**
     * @return                          Whether `position()` is relative to the listener.
     */
    virtual bool isRelative() const = 0;
    virtual void setRelative(bool relative) = 0;

    virtual AudioAttenuation attenuation() const = 0;
    virtual void setAttenuation(const AudioAttenuation &attenuation) = 0;

    virtual bool isLooping() const = 0;
    virtual void setLooping(bool looping) = 0;

    /**
     * @return                          Volume, in [0, 1].
     */
    virtual float volume() const = 0;

    /**
     * @param volume                    New volume, clamped into [0, 1].
     */
    virtual void setVolume(float volume) = 0;

    virtual AudioState state() const = 0;
    virtual void setState(AudioState state) = 0;

    /**
     * Drops the buffers that have already played from the queue, then appends a new one.
     *
     * @param buffer                    Buffer to append, created by the same context. All buffers on a queue must have
     *                                  the same bitness, channels and frequency.
     */
    virtual void enqueueBuffer(std::shared_ptr<AudioBuffer> buffer) = 0;

    /**
     * Stops the source and empties its queue.
     */
    virtual void clearBuffers() = 0;

    /**
     * @return                          Number of queued buffers that haven't played yet, including the one that's
     *                                  playing now.
     */
    virtual int queuedBufferCount() const = 0;

    void play() {
        setState(AUDIO_PLAYING);
    }

    void pause() {
        setState(AUDIO_PAUSED);
    }

    void stop() {
        setState(AUDIO_STOPPED);
    }
};
