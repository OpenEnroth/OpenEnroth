#pragma once

#include <list>
#include <memory>
#include <optional>

#include "Engine/Data/SoundEnums.h"
#include "Engine/Pid.h"

#include "Library/Geometry/Vec.h"

class AudioBuffer;
class AudioContext;
class AudioSource;

struct AudioSample {
    std::shared_ptr<AudioBuffer> buffer; // Null if the sound didn't decode.
    float volume = 0;
    std::optional<Vec3f> position; // In the level. Sounds without one are as loud wherever the party is.
};

struct AudioSamplePoolEntry {
    std::unique_ptr<AudioSource> source;
    SoundId id = SOUND_Invalid;
    Pid pid;
};

class AudioSamplePool {
 public:
    /**
     * @param context                   Context to play the samples through, must outlive the pool.
     * @param looping                   Whether samples play over and over until stopped.
     */
    AudioSamplePool(AudioContext *context, bool looping);
    ~AudioSamplePool();

    /**
     * Plays a sample even if the same one is already playing.
     *
     * @param sample                    Sample to play.
     * @param pid                       `Pid` for `isPlaying` and `stopPid` to find the sample by.
     * @return                          Whether the sample started playing.
     */
    SoundPlaybackResult playNew(const AudioSample &sample, Pid pid = Pid());

    /**
     * Plays a sample unless one with the same sound id is already playing.
     *
     * @param sample                    Sample to play.
     * @param id                        Sound id of the sample.
     * @param pid                       `Pid` for `isPlaying` and `stopPid` to find the sample by.
     * @return                          Whether the sample started playing, or was skipped.
     */
    SoundPlaybackResult playUniqueSoundId(const AudioSample &sample, SoundId id, Pid pid = Pid());

    /**
     * Plays a sample unless one with the same `Pid` is already playing.
     *
     * @param sample                    Sample to play.
     * @param pid                       `Pid` of what makes the sound.
     * @return                          Whether the sample started playing, or was skipped.
     */
    SoundPlaybackResult playUniquePid(const AudioSample &sample, Pid pid);

    void pause();
    void resume();
    void stop();
    void stopSoundId(SoundId soundId);
    void stopPid(Pid pid);
    bool isPlaying();
    bool isPlaying(Pid pid);
    void update();
    void setVolume(float value);

 private:
    SoundPlaybackResult play(const AudioSample &sample, SoundId id, Pid pid);

 private:
    AudioContext *_context = nullptr;
    std::list<AudioSamplePoolEntry> _samplePool;
    bool _looping = false;
};
