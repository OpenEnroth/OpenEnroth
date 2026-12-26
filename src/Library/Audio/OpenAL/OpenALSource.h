#pragma once

#include <deque>
#include <memory>

#include <al.h> // NOLINT: not a C system header.

#include "Library/Audio/Interface/AudioSource.h"

class OpenALBuffer;
class OpenALSharedState;

class OpenALSource : public AudioSource {
 public:
    /**
     * @param state                     Shared state of the context the source belongs to.
     * @param id                        OpenAL source, deleted in the destructor.
     */
    OpenALSource(OpenALSharedState *state, ALuint id);
    virtual ~OpenALSource();

    virtual Vec3f position() const override;
    virtual void setPosition(Vec3f position) override;

    virtual bool isRelative() const override;
    virtual void setRelative(bool relative) override;

    virtual AudioAttenuation attenuation() const override;
    virtual void setAttenuation(const AudioAttenuation &attenuation) override;

    virtual bool isLooping() const override;
    virtual void setLooping(bool looping) override;

    virtual float volume() const override;
    virtual void setVolume(float volume) override;

    virtual AudioState state() const override;
    virtual void setState(AudioState state) override;

    virtual void enqueueBuffer(std::shared_ptr<AudioBuffer> buffer) override;
    virtual void clearBuffers() override;
    virtual int queuedBufferCount() const override;

 private:
    /**
     * Unqueues the buffers that have played, and rewinds a stopped source so that the ones left on its queue can play.
     *
     * @param unplayedBufferCount       Number of buffers at the end of the queue to keep even if OpenAL counts them as
     *                                  processed.
     */
    void dropPlayedBuffers(int unplayedBufferCount);

    [[nodiscard]] ALint intParameter(ALenum parameter) const;
    void setIntParameter(ALenum parameter, ALint value);
    [[nodiscard]] float floatParameter(ALenum parameter) const;
    void setFloatParameter(ALenum parameter, float value);

 private:
    OpenALSharedState *_state = nullptr;
    ALuint _id = 0;
    std::deque<std::shared_ptr<OpenALBuffer>> _buffers; // Same buffers as in the OpenAL queue.
};
