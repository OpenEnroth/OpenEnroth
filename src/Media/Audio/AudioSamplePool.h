#pragma once

#include <list>
#include <memory>

#include "Engine/Data/SoundEnums.h"
#include "Engine/Pid.h"

class AudioSource;

struct AudioSamplePoolEntry {
    std::unique_ptr<AudioSource> source;
    SoundId id = SOUND_Invalid;
    Pid pid;
};

class AudioSamplePool {
 public:
    explicit AudioSamplePool(bool looping);
    ~AudioSamplePool();

    SoundPlaybackResult playNew(std::unique_ptr<AudioSource> source);
    SoundPlaybackResult playUniqueSoundId(std::unique_ptr<AudioSource> source, SoundId id);
    SoundPlaybackResult playUniquePid(std::unique_ptr<AudioSource> source, Pid pid);
    void pause();
    void resume();
    void stop();
    void stopSoundId(SoundId soundId);
    void stopPid(Pid pid);
    bool isPlaying(Pid pid);
    void update();
    void setVolume(float value);

 private:
    SoundPlaybackResult play(std::unique_ptr<AudioSource> source, SoundId id, Pid pid);

 private:
    std::list<AudioSamplePoolEntry> _samplePool;
    bool _looping = false;
};
