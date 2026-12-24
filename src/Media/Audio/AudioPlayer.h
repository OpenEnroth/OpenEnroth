#pragma once

#include <memory>
#include <optional>
#include <string>
#include <unordered_map>

#include "Engine/Data/SoundEnums.h"
#include "Engine/Pid.h"
#include "Engine/Spells/SpellEnums.h"

#include "Library/Geometry/Vec.h"
#include "Library/Snd/SndReader.h"

#include "Utility/Memory/Blob.h"

#include "AudioSamplePool.h"
#include "SoundInfo.h"

class AudioBuffer;
class AudioContext;
class AudioSource;
class MusicStream;

class AudioPlayer {
 public:
    AudioPlayer();
    virtual ~AudioPlayer();

    /**
     * @param context                   Context to play all sounds and music through, must outlive the player.
     */
    void Initialize(AudioContext *context);
    void UpdateVolumeFromConfig();

    Blob LoadSound(std::string_view pSoundName);

    void SetMasterVolume(int level);
    void SetVoiceVolume(int level);
    void SetMusicVolume(int level);

    void MusicPlayTrack(MusicId eTrack);
    void MusicStart();
    void MusicStop();
    void MusicPause();
    void MusicResume();

    /**
     * Keeps the music going, should be called every frame on every screen.
     */
    void updateMusic();

    void UpdateSounds();
    void pauseAllSounds();
    void pauseLooping();
    void resumeSounds();
    void stopSounds();
    void stopVoiceSounds();
    void stopWalkingSounds();
    bool isWalkingSoundPlays();

    bool isPlaying(Pid pid);

    /**
     * Returns length of sound in seconds.
     *
     * @param eSoundID                  ID of sound.
     */
    float getSoundLength(SoundId eSoundID);

    /**
     * Play sound.
     *
     * @param eSoundID                  ID of sound.
     * @param mode                      Playback mode.
     * @param pid                       `Pid` of sound source.
     */
    void playSound(SoundId eSoundID, SoundPlaybackMode mode, Pid pid = Pid());

    /**
     * Play sound of spell casting or spell sprite impact.
     *
     * @param spell                     Spell ID of spell. Indexes into `SpellSoundIds`.
     * @param is_impact                 Indicates sound of spell impact, if true sound ID
     *                                  will be SpellSoundIds[spell] + 1.
     * @param mode                      Playback mode.
     * @param pid                       `Pid` of sound originator. See `playSound` description.
     */
    void playSpellSound(SpellId spell, bool is_impact, SoundPlaybackMode mode, Pid pid = Pid());

    /**
     * Play generic UI sound.
     * Generic sounds are played in non-exclusive mode - it meand that each call to this function
     * will play sound even if sound with the same ID has not finished playing.
     *
     * @param id                        ID of sound.
     */
    void playUISound(SoundId id) {
        playSound(id, SOUND_MODE_UI);
    }

    /**
     * Play sound in exclusive mode.
     * It means that if sound with the same ID has not finished playing it's playing be stopped
     * and then restarted from beginning.
     *
     * @param id                        ID of sound.
     */
    void playExclusiveSound(SoundId id) {
        playSound(id, SOUND_MODE_EXCLUSIVE);
    }

    /**
     * Play sound in non-resetable mode.
     * It means that if sound with the same ID has not finished playing, this call is effectively ignored.
     * New playing of such sound can only start when previous one has finished playing.
     *
     * @param id                        ID of sound.
     */
    void playNonResetableSound(SoundId id) {
        playSound(id, SOUND_MODE_NON_RESETTABLE);
    }

    /**
     * Play sound of party walking.
     * Semantics generally is the same as for exclusive sounds but with additional
     * tracking to stop walking sound when needed.
     *
     * @param id                        ID of sound.
     */
    void playWalkSound(SoundId id) {
        // All walk sounds originally used Pid 804 which is Pid(OBJECT_Character, 100)
        playSound(id, SOUND_MODE_WALKING);
    }

    /**
     * Play sound of houses.
     * To avoid multiple sounds when entering/leaving repeatedly sounds needs to be stopped.
     *
     * @param id                        ID of sound.
     * @param isSpeech                  true if this is house greet/goodbye speech.
     *                                  false if this is entering/cloosing UI sound.
     */
    void playHouseSound(SoundId id, bool isSpeech) {
        // Speech sounds originally used Pid 806 which is Pid(OBJECT_Face, 100)
        // Opening/closing sounds originally used Pid 814 which is Pid(OBJECT_Face, 101)
        playSound(id, isSpeech ? SOUND_MODE_HOUSE_SPEECH : SOUND_MODE_HOUSE_DOOR);
    }

 private:
    struct Sound {
        std::shared_ptr<AudioBuffer> buffer; // Null if the sound didn't decode.
        float length = 0; // In seconds.
    };

    /**
     * Loads and decodes a sound, or returns the one loaded before.
     *
     * @param info                      Sound to load.
     * @return                          Loaded sound, or `nullptr` if there is no data for it.
     */
    const Sound *loadSound(const SoundInfo &info);

    /**
     * @param sound                     Sound to play.
     * @param volume                    Volume to play it at.
     * @param position                  Sound position in the level, or `std::nullopt` to play it at the same volume
     *                                  wherever the party is.
     * @return                          New stopped source with the sound queued, or `nullptr` on error.
     */
    std::unique_ptr<AudioSource> createSource(const Sound &sound, float volume, std::optional<Vec3f> position = std::nullopt);

 private:
    AudioContext *_context = nullptr;
    bool bPlayerReady = false;
    MusicId currentMusicTrack = MUSIC_INVALID;
    float uMasterVolume = 0;
    float uMusicVolume = 0;
    float uVoiceVolume = 0;
    std::unique_ptr<MusicStream> _musicStream;

    std::unordered_map<SoundId, Sound> _sounds;
    AudioSamplePool _voiceSoundPool = AudioSamplePool(false);
    AudioSamplePool _regularSoundPool = AudioSamplePool(false);
    AudioSamplePool _loopingSoundPool = AudioSamplePool(true);
    std::unique_ptr<AudioSource> _walkingSource;
    SndReader _sndReader;
};

extern std::unique_ptr<AudioPlayer> pAudioPlayer;

void PlayLevelMusic();
