#include "ContextAudioSample.h"

#include <cassert>
#include <memory>

#include "Library/Audio/Interface/AudioContext.h"
#include "Library/Audio/Interface/AudioSource.h"

#include "ContextAudioDataSource.h"

ContextAudioSample::ContextAudioSample(AudioContext *context) : _context(context) {
    assert(context);
}

ContextAudioSample::~ContextAudioSample() = default;

bool ContextAudioSample::Open(PAudioDataSource dataSource) {
    if (!dataSource)
        return false;

    std::shared_ptr<ContextAudioDataSource> contextDataSource = std::dynamic_pointer_cast<ContextAudioDataSource>(dataSource);
    assert(contextDataSource);
    if (!contextDataSource->Open())
        return false;

    _source = _context->createSource();
    if (!_source)
        return false;

    _source->enqueueBuffer(contextDataSource->buffer());
    return true;
}

bool ContextAudioSample::IsValid() {
    return _source != nullptr;
}

bool ContextAudioSample::IsStopped() {
    return !IsValid() || _source->state() == AUDIO_STOPPED;
}

bool ContextAudioSample::Play(bool loop, bool positioned) {
    if (!IsValid())
        return false;

    _source->setRelative(!positioned);
    if (positioned) {
        _source->setPosition(_position);
        _source->setMaxDistance(_maxDistance);
    } else {
        _source->setPosition(Vec3f());
        _source->setMaxDistance(2000.0f);
    }
    _source->setVolume(_volume);
    _source->setLooping(loop);
    _source->play();
    return true;
}

bool ContextAudioSample::Stop() {
    if (!IsValid())
        return false;

    _source->stop();
    return true;
}

bool ContextAudioSample::Pause() {
    if (!IsValid() || _source->state() != AUDIO_PLAYING)
        return false;

    _source->pause();
    return true;
}

bool ContextAudioSample::Resume() {
    if (!IsValid() || _source->state() != AUDIO_PAUSED)
        return false;

    _source->play();
    return true;
}

bool ContextAudioSample::SetVolume(float volume) {
    _volume = volume;
    if (IsValid())
        _source->setVolume(volume);
    return true;
}

bool ContextAudioSample::SetPosition(float x, float y, float z, float maxDistance) {
    _position = Vec3f(x, y, z);
    _maxDistance = maxDistance;
    if (IsValid()) {
        _source->setPosition(_position);
        _source->setMaxDistance(maxDistance);
    }
    return true;
}
