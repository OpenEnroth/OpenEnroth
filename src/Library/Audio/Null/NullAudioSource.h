#pragma once

#include <cstdint>
#include <deque>
#include <memory>

#include "Library/Audio/Interface/AudioSource.h"

class NullAudioSharedState;
class NullAudioBuffer;

class NullAudioSource : public AudioSource {
 public:
    explicit NullAudioSource(NullAudioSharedState *state);
    virtual ~NullAudioSource();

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
    struct Playback {
        AudioState state = AUDIO_STOPPED;
        int64_t positionUs = 0; // Offset from the start of the queue.
    };

    /**
     * @param nowMs                     Context time.
     * @return                          Playback state at `nowMs`, carried forward from the one stored by the last
     *                                  `sync()`.
     */
    [[nodiscard]] Playback playback(int64_t nowMs) const;

    /**
     * Brings the stored playback state up to the current context time.
     */
    void sync();

    void dropPlayedBuffers();

    [[nodiscard]] int64_t queueLengthUs() const;
    [[nodiscard]] int playedBufferCount(const Playback &playback) const;

 private:
    NullAudioSharedState *_state = nullptr;
    Vec3f _position;
    bool _relative = false;
    AudioAttenuation _attenuation;
    bool _looping = false;
    float _volume = 1;
    std::deque<std::shared_ptr<NullAudioBuffer>> _buffers;
    Playback _playback; // As of `_syncTimeMs`.
    int64_t _syncTimeMs = 0;
};
