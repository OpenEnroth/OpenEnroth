#include "AudioSamplePool.h"

#include <algorithm>
#include <cassert>
#include <memory>
#include <utility>

#include "Library/Audio/Interface/AudioBuffer.h"
#include "Library/Audio/Interface/AudioContext.h"
#include "Library/Audio/Interface/AudioSource.h"

static constexpr AudioAttenuation SOUND_ATTENUATION = {.referenceDistance = 300.0f, .maxDistance = 60000.0f, .rolloffFactor = 1.5f};

AudioSamplePool::AudioSamplePool(AudioContext *context, bool looping) : _context(context), _looping(looping) {
    assert(context);
}

AudioSamplePool::~AudioSamplePool() = default;

SoundPlaybackResult AudioSamplePool::playNew(const AudioSample &sample, Pid pid) {
    update();
    return play(sample, SOUND_Invalid, pid);
}

SoundPlaybackResult AudioSamplePool::playUniqueSoundId(const AudioSample &sample, SoundId id, Pid pid) {
    update();
    if (std::ranges::contains(_samplePool, id, &AudioSamplePoolEntry::id))
        return SOUND_PLAYBACK_SKIPPED;
    return play(sample, id, pid);
}

SoundPlaybackResult AudioSamplePool::playUniquePid(const AudioSample &sample, Pid pid) {
    if (isPlaying(pid))
        return SOUND_PLAYBACK_SKIPPED;
    return play(sample, SOUND_Invalid, pid);
}

void AudioSamplePool::pause() {
    for (AudioSamplePoolEntry &entry : _samplePool)
        entry.source->pause();
}

void AudioSamplePool::resume() {
    for (AudioSamplePoolEntry &entry : _samplePool)
        entry.source->play();
}

void AudioSamplePool::stop() {
    _samplePool.clear();
}

void AudioSamplePool::stopSoundId(SoundId soundId) {
    assert(soundId != SOUND_Invalid);
    std::erase_if(_samplePool, [&](const AudioSamplePoolEntry &entry) { return entry.id == soundId; });
}

void AudioSamplePool::stopPid(Pid pid) {
    assert(pid != Pid());
    std::erase_if(_samplePool, [&](const AudioSamplePoolEntry &entry) { return entry.pid == pid; });
}

bool AudioSamplePool::isPlaying() {
    update();
    return !_samplePool.empty();
}

bool AudioSamplePool::isPlaying(Pid pid) {
    update();
    return std::ranges::contains(_samplePool, pid, &AudioSamplePoolEntry::pid);
}

void AudioSamplePool::update() {
    std::erase_if(_samplePool, [](const AudioSamplePoolEntry &entry) { return entry.source->state() == AUDIO_STOPPED; });
}

void AudioSamplePool::setVolume(float value) {
    for (AudioSamplePoolEntry &entry : _samplePool)
        entry.source->setVolume(value);
}

SoundPlaybackResult AudioSamplePool::play(const AudioSample &sample, SoundId id, Pid pid) {
    if (!sample.buffer)
        return SOUND_PLAYBACK_FAILED;

    std::unique_ptr<AudioSource> source = _context->createSource();
    if (!source)
        return SOUND_PLAYBACK_FAILED;

    source->enqueueBuffer(sample.buffer);
    source->setVolume(sample.volume);
    if (sample.position) {
        source->setPosition(*sample.position);
        source->setAttenuation(SOUND_ATTENUATION);
    } else {
        source->setRelative(true);
    }
    source->setLooping(_looping);
    source->play();
    _samplePool.push_back({std::move(source), id, pid});
    return SOUND_PLAYBACK_SUCCEEDED;
}
