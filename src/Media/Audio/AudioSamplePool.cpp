#include "AudioSamplePool.h"

#include <algorithm>
#include <cassert>
#include <memory>
#include <utility>

#include "Library/Audio/Interface/AudioSource.h"

AudioSamplePool::AudioSamplePool(bool looping) : _looping(looping) {}

AudioSamplePool::~AudioSamplePool() = default;

SoundPlaybackResult AudioSamplePool::playNew(std::unique_ptr<AudioSource> source) {
    update();
    return play(std::move(source), SOUND_Invalid, Pid());
}

SoundPlaybackResult AudioSamplePool::playUniqueSoundId(std::unique_ptr<AudioSource> source, SoundId id) {
    update();
    if (std::ranges::contains(_samplePool, id, &AudioSamplePoolEntry::id))
        return SOUND_PLAYBACK_SKIPPED;
    return play(std::move(source), id, Pid());
}

SoundPlaybackResult AudioSamplePool::playUniquePid(std::unique_ptr<AudioSource> source, Pid pid) {
    if (isPlaying(pid))
        return SOUND_PLAYBACK_SKIPPED;
    return play(std::move(source), SOUND_Invalid, pid);
}

void AudioSamplePool::pause() {
    for (AudioSamplePoolEntry &entry : _samplePool)
        entry.source->pause();
}

void AudioSamplePool::resume() {
    for (AudioSamplePoolEntry &entry : _samplePool)
        if (entry.source->state() == AUDIO_PAUSED) // Playing a stopped source would start it over.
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

SoundPlaybackResult AudioSamplePool::play(std::unique_ptr<AudioSource> source, SoundId id, Pid pid) {
    if (!source)
        return SOUND_PLAYBACK_FAILED;
    source->setLooping(_looping);
    source->play();
    _samplePool.push_back({std::move(source), id, pid});
    return SOUND_PLAYBACK_SUCCEEDED;
}
