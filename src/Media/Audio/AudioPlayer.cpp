#include "AudioPlayer.h"

#include <cmath>
#include <algorithm>
#include <memory>
#include <string>
#include <utility>

#include "Engine/Graphics/Indoor.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Spells/Spells.h"
#include "Engine/Party.h"
#include "Engine/Engine.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Resources/EngineFileSystem.h"
#include "Engine/EngineCallObserver.h"

#include "GUI/GUIWindow.h"

#include "Media/AudioBufferDataSource.h"

#include "Library/Audio/Interface/AudioBuffer.h"
#include "Library/Audio/Interface/AudioContext.h"
#include "Library/Audio/Interface/AudioSource.h"
#include "Library/Logger/Logger.h"

#include "MusicStream.h"
#include "SoundList.h"

std::unique_ptr<AudioPlayer> pAudioPlayer;

static constexpr std::array<float, 10> pSoundVolumeLevels = {{
    0.0000000f, 0.1099999f, 0.2199999f, 0.3300000f, 0.4399999f,
    0.5500000f, 0.6600000f, 0.7699999f, 0.8799999f, 0.9700000f
}};

constexpr Pid FAKE_HOUSE_DOOR_PID = Pid::fromPacked(-7);
constexpr Pid FAKE_HOUSE_SPEECH_PID = Pid::fromPacked(-6);

static constexpr AudioAttenuation SOUND_ATTENUATION = {.referenceDistance = 300.0f, .maxDistance = 60000.0f, .rolloffFactor = 1.5f};

AudioPlayer::AudioPlayer() = default;
AudioPlayer::~AudioPlayer() = default;

void AudioPlayer::MusicPlayTrack(MusicId eTrack) {
    if (currentMusicTrack == eTrack)
        return;

    if (!engine->config->debug.NoSound.value() && bPlayerReady) {
        MusicStop();

        std::string file_path = fmt::format("music/{}.mp3", std::to_underlying(eTrack));
        if (!dfs->exists(file_path)) {
            MM_WARNING("AudioPlayer: {} not found", file_path);
            return;
        }

        _musicStream = MusicStream::create(_context, dfs->read(file_path));
        if (_musicStream) {
            currentMusicTrack = eTrack;

            _musicStream->setVolume(uMusicVolume);
            if (uMusicVolume != 0.0)
                _musicStream->play();
        }
    }
}

void AudioPlayer::MusicStart() {}

void AudioPlayer::MusicStop() {
    _musicStream.reset();
    currentMusicTrack = MUSIC_INVALID;
}

void AudioPlayer::MusicPause() {
    if (_musicStream)
        _musicStream->pause();
}

void AudioPlayer::MusicResume() {
    if (_musicStream)
        _musicStream->play();
}

void AudioPlayer::updateMusic() {
    if (_musicStream)
        _musicStream->update();
}

void AudioPlayer::SetMusicVolume(int level) {
    level = std::clamp(level, 0, 9);
    uMusicVolume = pSoundVolumeLevels[level];

    if (!_musicStream)
        return;

    _musicStream->setVolume(uMusicVolume);
    if (level == 0) {
        MusicPause();
    } else {
        MusicResume();
    }
}

void AudioPlayer::SetMasterVolume(int level) {
    level = std::clamp(level, 0, 9);
    uMasterVolume = pSoundVolumeLevels[level];

    _regularSoundPool.setVolume(uMasterVolume);
    _loopingSoundPool.setVolume(uMasterVolume);
    if (_walkingSource)
        _walkingSource->setVolume(uMasterVolume);
}

void AudioPlayer::SetVoiceVolume(int level) {
    level = std::clamp(level, 0, 9);
    uVoiceVolume = pSoundVolumeLevels[level];

    _voiceSoundPool.setVolume(uVoiceVolume);
}

void AudioPlayer::stopSounds() {
    if (!bPlayerReady)
        return;

    _voiceSoundPool.stop();
    _regularSoundPool.stop();
    _loopingSoundPool.stop();
    _walkingSource.reset();
}

void AudioPlayer::stopVoiceSounds() {
    if (!bPlayerReady)
        return;

    _voiceSoundPool.stop();
}

void AudioPlayer::stopWalkingSounds() {
    _walkingSource.reset();
}

void AudioPlayer::resumeSounds() {
    _voiceSoundPool.resume();
    _regularSoundPool.resume();
    _loopingSoundPool.resume();
    if (_walkingSource && _walkingSource->state() == AUDIO_PAUSED)
        _walkingSource->play();
}

void AudioPlayer::playSound(SoundId eSoundID, SoundPlaybackMode mode, Pid pid) {
    if (!bPlayerReady)
        return;

    //logger->Info("AudioPlayer: trying to load sound id {}", eSoundID);

    // TODO(pskelton): do we need to reinstate this optimisation? dropped to allow better sound tracing
    if (/*engine->config->settings.SoundLevel.value() < 1 ||*/ eSoundID == SOUND_Invalid)
        return;

    SoundInfo *si = pSoundList->soundInfo(eSoundID);
    if (!si) {
        MM_WARNING("AudioPlayer: sound id {} not found", std::to_underlying(eSoundID));
        return;
    }

    //logger->Info("AudioPlayer: sound id {} found as '{}'", eSoundID, si.sName);

    const Sound *sound = loadSound(*si);
    if (!sound)
        return;

    SoundPlaybackResult result = SOUND_PLAYBACK_INVALID;

    if (mode == SOUND_MODE_UI) {
        result = _regularSoundPool.playNew(createSource(*sound, uMasterVolume));
    } else if (mode == SOUND_MODE_EXCLUSIVE) {
        _regularSoundPool.stopSoundId(eSoundID);
        result = _regularSoundPool.playUniqueSoundId(createSource(*sound, uMasterVolume), eSoundID);
    } else if (mode == SOUND_MODE_NON_RESETTABLE) {
        result = _regularSoundPool.playUniqueSoundId(createSource(*sound, uMasterVolume), eSoundID);
    } else if (mode == SOUND_MODE_WALKING) {
        _walkingSource = createSource(*sound, uMasterVolume);
        if (_walkingSource)
            _walkingSource->play();
    } else if (mode == SOUND_MODE_MUSIC) {
        _regularSoundPool.stopSoundId(eSoundID);
        result = _regularSoundPool.playUniqueSoundId(createSource(*sound, uMusicVolume), eSoundID);
    } else if (mode == SOUND_MODE_SPEECH) {
        _regularSoundPool.stopSoundId(eSoundID);
        result = _regularSoundPool.playUniqueSoundId(createSource(*sound, uVoiceVolume), eSoundID);
    } else if (mode == SOUND_MODE_HOUSE_DOOR || mode == SOUND_MODE_HOUSE_SPEECH) {
        pid = mode == SOUND_MODE_HOUSE_DOOR ? FAKE_HOUSE_DOOR_PID : FAKE_HOUSE_SPEECH_PID;
        _regularSoundPool.stopPid(pid);
        result = _regularSoundPool.playUniquePid(createSource(*sound, uMasterVolume), pid);
    } else {
        assert(pid);

        ObjectType object_type = pid.type();
        int object_id = pid.id();
        switch (object_type) {
            case OBJECT_Door: {
                assert(uCurrentlyLoadedLevelType == LEVEL_INDOOR);
                assert((int)object_id < pIndoor->doors.size());

                Vec3f position = pIndoor->doors[object_id].offsets[0];
                result = _regularSoundPool.playUniquePid(createSource(*sound, uMasterVolume, position), pid);

                break;
            }

            case OBJECT_Character: {
                result = _voiceSoundPool.playUniquePid(createSource(*sound, uVoiceVolume), pid);

                break;
            }

            case OBJECT_Actor: {
                assert(object_id < pActors.size());

                // TODO(pskelton): Vanilla sounds like it does unique id but as exclusives
                // Actors play unique sounds between them. Avoids issues where in a real time mob you are hit with a cacophony of overlapping attack noises.
                result = _regularSoundPool.playUniqueSoundId(createSource(*sound, uMasterVolume, pActors[object_id].pos), eSoundID);

                break;
            }

            case OBJECT_Decoration: {
                assert(object_id < pLevelDecorations.size());

                result = _loopingSoundPool.playNew(createSource(*sound, uMasterVolume, pLevelDecorations[object_id].vPosition));

                break;
            }

            case OBJECT_Sprite: {
                assert(object_id < pSpriteObjects.size());

                result = _regularSoundPool.playUniquePid(createSource(*sound, uMasterVolume, pSpriteObjects[object_id].vPosition), pid);
                break;
            }

            case OBJECT_Face: {
                result = _regularSoundPool.playUniquePid(createSource(*sound, uMasterVolume), pid);

                break;
            }

            default: {
                result = _regularSoundPool.playNew(createSource(*sound, uMasterVolume));
                MM_WARNING("Unexpected object type from Pid in playSound");
                break;
            }
        }
    }

    if ((result == SOUND_PLAYBACK_FAILED || result == SOUND_PLAYBACK_SUCCEEDED) && engine->callObserver)
        engine->callObserver->notify(CALL_PLAY_SOUND, eSoundID);

    switch (result) {
        case SOUND_PLAYBACK_FAILED:
            if (si->name.empty()) {
                MM_WARNING("AudioPlayer: failed to play audio {}", std::to_underlying(eSoundID));
            } else {
                MM_WARNING("AudioPlayer: failed to play audio {} with name '{}'", std::to_underlying(eSoundID), si->name);
            }
            break;
        case SOUND_PLAYBACK_SKIPPED:
            if (si->name.empty()) {
                MM_TRACE("AudioPlayer: skipped playing sound {}", std::to_underlying(eSoundID));
            } else {
                MM_TRACE("AudioPlayer: skipped playing sound {} with name '{}'", std::to_underlying(eSoundID), si->name);
            }
            break;
        case SOUND_PLAYBACK_SUCCEEDED:
            if (si->name.empty()) {
                MM_TRACE("AudioPlayer: playing sound {}", std::to_underlying(eSoundID));
            } else {
                MM_TRACE("AudioPlayer: playing sound {} with name '{}'", std::to_underlying(eSoundID), si->name);
            }
            break;
        default:
            break;
    }
}

const AudioPlayer::Sound *AudioPlayer::loadSound(const SoundInfo &info) {
    if (auto pos = _sounds.find(info.soundId); pos != _sounds.end())
        return &pos->second;

    Blob data;
    if (!info.name.empty())
        data = LoadSound(info.name);

    if (!data) {
        MM_WARNING("AudioPlayer: failed to load sound {} ({})", std::to_underlying(info.soundId), info.name);
        return nullptr;
    }

    PAudioDataSource dataSource = CreateAudioBufferDataSource(std::move(data));
    std::shared_ptr<AudioBuffer> buffer = _context->createBuffer(decodeAudio(dataSource.get()));
    return &_sounds.emplace(info.soundId, Sound {std::move(buffer), dataSource->GetDuration()}).first->second;
}

std::unique_ptr<AudioSource> AudioPlayer::createSource(const Sound &sound, float volume, std::optional<Vec3f> position) {
    if (!sound.buffer)
        return nullptr;

    std::unique_ptr<AudioSource> result = _context->createSource();
    if (!result)
        return nullptr;

    result->enqueueBuffer(sound.buffer);
    result->setVolume(volume);
    if (position) {
        result->setPosition(*position);
        result->setAttenuation(SOUND_ATTENUATION);
    } else {
        result->setRelative(true);
    }
    return result;
}

void AudioPlayer::UpdateSounds() {
    if (!bPlayerReady)
        return;

    float pitch = M_PI * pParty->_viewPitch / 1024.f;
    float yaw = M_PI * pParty->_viewYaw / 1024.f;

    Vec3f forward(std::cos(pitch) * std::cos(yaw), std::cos(pitch) * std::sin(yaw), -std::sin(pitch));
    _context->setListenerOrientation(forward, Vec3f(0, 0, 1));
    _context->setListenerPosition(pParty->pos);

    _voiceSoundPool.update();
    _regularSoundPool.update();
    _loopingSoundPool.update();

    if (current_screen_type != SCREEN_GAME)
        stopWalkingSounds();
    if (!isWalkingSoundPlays())
        _walkingSource.reset();
}

void AudioPlayer::pauseAllSounds() {
    _voiceSoundPool.pause();
    _regularSoundPool.pause();
    _loopingSoundPool.pause();
    if (_walkingSource)
        _walkingSource->pause();
}

void AudioPlayer::pauseLooping() {
    _loopingSoundPool.pause();
}

bool AudioPlayer::isWalkingSoundPlays() {
    return _walkingSource && _walkingSource->state() != AUDIO_STOPPED;
}

bool AudioPlayer::isPlaying(Pid pid) {
    assert(pid);

    return _voiceSoundPool.isPlaying(pid) || _regularSoundPool.isPlaying(pid) || _loopingSoundPool.isPlaying(pid);
}

float AudioPlayer::getSoundLength(SoundId eSoundID) {
    SoundInfo* si = pSoundList->soundInfo(eSoundID);
    if (!si) {
        MM_WARNING("AudioPlayer: sound id {} not found", std::to_underlying(eSoundID));
        return 0.0f;
    }

    const Sound *sound = loadSound(*si);
    return sound ? sound->length : 0.0f;
}

void AudioPlayer::Initialize(AudioContext *context) {
    assert(context);

    _context = context;
    currentMusicTrack = MUSIC_INVALID;
    uMasterVolume = 127;

    UpdateVolumeFromConfig();
    _sndReader.open(dfs->read("sounds/audio.snd"));

    bPlayerReady = true;
}

void AudioPlayer::UpdateVolumeFromConfig() {
    SetMasterVolume(engine->config->settings.SoundLevel.value());
    SetVoiceVolume(engine->config->settings.VoiceLevel.value());
    SetMusicVolume(engine->config->settings.MusicLevel.value());
}

void PlayLevelMusic() {
    if (engine->_currentLoadedMapId != MAP_INVALID)
        pAudioPlayer->MusicPlayTrack(pMapTable->pInfos[engine->_currentLoadedMapId].musicId);
}

Blob AudioPlayer::LoadSound(std::string_view pSoundName) {
    if (!_sndReader.exists(pSoundName)) {
        MM_WARNING("AudioPlayer: {} can't load sound header!", pSoundName);
        return Blob();
    }

    return _sndReader.read(pSoundName);
}

void AudioPlayer::playSpellSound(SpellId spell, bool is_impact, SoundPlaybackMode mode, Pid pid) {
    if (spell != SPELL_NONE)
        playSound(static_cast<SoundId>(SpellSoundIds[spell] + is_impact), mode, pid);
}
