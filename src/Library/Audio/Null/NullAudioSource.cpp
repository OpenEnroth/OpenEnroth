#include "NullAudioSource.h"

#include <algorithm>
#include <cassert>
#include <memory>
#include <utility>

#include "NullAudioBuffer.h"
#include "NullAudioSharedState.h"

NullAudioSource::NullAudioSource(NullAudioSharedState *state) : _state(state) {
    assert(state);

    _state->registerSource(this);
}

NullAudioSource::~NullAudioSource() {
    _state->unregisterSource(this);
}

Vec3f NullAudioSource::position() const {
    return _position;
}

void NullAudioSource::setPosition(Vec3f position) {
    _position = position;
}

bool NullAudioSource::isRelative() const {
    return _relative;
}

void NullAudioSource::setRelative(bool relative) {
    _relative = relative;
}

AudioAttenuation NullAudioSource::attenuation() const {
    return _attenuation;
}

void NullAudioSource::setAttenuation(const AudioAttenuation &attenuation) {
    _attenuation = attenuation;
}

bool NullAudioSource::isLooping() const {
    return _looping;
}

void NullAudioSource::setLooping(bool looping) {
    sync();
    _looping = looping;
}

float NullAudioSource::volume() const {
    return _volume;
}

void NullAudioSource::setVolume(float volume) {
    _volume = std::clamp(volume, 0.0f, 1.0f);
}

AudioState NullAudioSource::state() const {
    return playback(_state->nowMs()).state;
}

void NullAudioSource::setState(AudioState state) {
    sync();

    switch (state) {
    default:
        assert(false);
        [[fallthrough]];
    case AUDIO_STOPPED:
        if (_playback.state != AUDIO_STOPPED)
            _playback = {AUDIO_STOPPED, queueLengthUs()}; // Every queued buffer counts as played after a stop.
        break;
    case AUDIO_PAUSED:
        if (_playback.state == AUDIO_PLAYING)
            _playback.state = AUDIO_PAUSED;
        break;
    case AUDIO_PLAYING:
        dropPlayedBuffers();
        if (_buffers.empty())
            break;
        if (_playback.state == AUDIO_STOPPED)
            _playback.positionUs = 0;
        _playback.state = AUDIO_PLAYING;
        break;
    }
}

void NullAudioSource::enqueueBuffer(std::shared_ptr<AudioBuffer> buffer) {
    assert(dynamic_cast<NullAudioBuffer *>(buffer.get()));

    sync();
    dropPlayedBuffers();
    _buffers.push_back(std::static_pointer_cast<NullAudioBuffer>(std::move(buffer)));
}

void NullAudioSource::clearBuffers() {
    _buffers.clear();
    _playback = {};
}

int NullAudioSource::queuedBufferCount() const {
    return static_cast<int>(_buffers.size()) - playedBufferCount(playback(_state->nowMs()));
}

NullAudioSource::Playback NullAudioSource::playback(int64_t nowMs) const {
    if (_playback.state != AUDIO_PLAYING)
        return _playback;

    int64_t lengthUs = queueLengthUs();
    assert(lengthUs > 0);

    int64_t positionUs = _playback.positionUs + (nowMs - _syncTimeMs) * 1000;
    if (_looping)
        return {AUDIO_PLAYING, positionUs % lengthUs};
    if (positionUs >= lengthUs)
        return {AUDIO_STOPPED, lengthUs};
    return {AUDIO_PLAYING, positionUs};
}

void NullAudioSource::sync() {
    int64_t nowMs = _state->nowMs();
    _playback = playback(nowMs);
    _syncTimeMs = nowMs;
}

void NullAudioSource::dropPlayedBuffers() {
    for (int i = playedBufferCount(_playback); i > 0; i--) {
        _playback.positionUs -= _buffers.front()->lengthUs();
        _buffers.pop_front();
    }
}

int64_t NullAudioSource::queueLengthUs() const {
    int64_t result = 0;
    for (const std::shared_ptr<NullAudioBuffer> &buffer : _buffers)
        result += buffer->lengthUs();
    return result;
}

int NullAudioSource::playedBufferCount(const Playback &playback) const {
    if (_looping)
        return 0;

    int result = 0;
    int64_t endUs = 0;
    for (const std::shared_ptr<NullAudioBuffer> &buffer : _buffers) {
        endUs += buffer->lengthUs();
        if (endUs > playback.positionUs)
            break;
        result++;
    }
    return result;
}
