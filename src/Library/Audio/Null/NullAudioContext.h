#pragma once

#include <cstdint>
#include <functional>
#include <memory>

#include "Library/Audio/Interface/AudioContext.h"

class NullAudioSharedState;

/**
 * Audio context that makes no sound. Its sources still go through the motions of playing, and take as long to play
 * their buffers as real audio would, in the time of the clock passed to the constructor.
 *
 * The context and all of its sources must only be used by one thread at a time.
 */
class NullAudioContext : public AudioContext {
 public:
    /**
     * @param clock                     Clock in milliseconds. The context's time follows it forward, and stands still
     *                                  while it goes back.
     */
    explicit NullAudioContext(std::function<int64_t()> clock);
    virtual ~NullAudioContext();

    virtual Vec3f listenerPosition() const override;
    virtual void setListenerPosition(Vec3f position) override;

    virtual Vec3f listenerForward() const override;
    virtual Vec3f listenerUp() const override;
    virtual void setListenerOrientation(Vec3f forward, Vec3f up) override;

    virtual std::shared_ptr<AudioBuffer> createBuffer(const PcmData &pcm) override;
    virtual std::unique_ptr<AudioSource> createSource() override;

 private:
    std::unique_ptr<NullAudioSharedState> _state;
    Vec3f _listenerPosition;
    Vec3f _listenerForward = Vec3f(0, 0, -1); // OpenAL's default orientation.
    Vec3f _listenerUp = Vec3f(0, 1, 0);
};
