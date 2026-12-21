#pragma once

#include <memory>

#include "Media/AudioSample.h"

#include "Library/Geometry/Vec.h"

class AudioContext;
class AudioSource;

/**
 * Sound effect that plays a `ContextAudioDataSource` through an `AudioContext` source, the way `AudioSample16`
 * plays an `OpenALAudioDataSource` through OpenAL.
 */
class ContextAudioSample : public IAudioSample {
 public:
    explicit ContextAudioSample(AudioContext *context);
    virtual ~ContextAudioSample() override;

    virtual bool Open(PAudioDataSource dataSource) override;
    virtual bool IsValid() override;
    virtual bool IsStopped() override;

    virtual bool Play(bool loop = false, bool positioned = false) override;
    virtual bool Stop() override;
    virtual bool Pause() override;
    virtual bool Resume() override;
    virtual bool SetVolume(float volume) override;
    virtual bool SetPosition(float x, float y, float z, float maxDistance) override;

 private:
    AudioContext *_context = nullptr;
    std::unique_ptr<AudioSource> _source;
    Vec3f _position;
    float _maxDistance = 0;
    float _volume = 0;
};
