#include "OptionsScreen.h"

#include <array>
#include <memory>
#include <string>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Localization.h"

#include "GUI/GUIEnums.h"

#include "Media/Audio/AudioPlayer.h"

#include "KeyBindingsScreen.h"
#include "OpenScreens.h"
#include "VideoOptionsScreen.h"

OptionsScreen::OptionsScreen() {
    setScreenType(SCREEN_OPTIONS);

    view()->setBackground(assets->getIcon("options"));
    _background.setImage(assets->getIcon("ControlBG"));
    view()->addChild(&_background, {0, 124});

    std::array<int, 3> turnSpeeds = {128, 64, 0};
    std::array<const char *, 3> turnSpeedImages = {"con_16x", "con_32x", "con_Smoo"};
    std::array<int, 3> turnSpeedX = {14, 85, 156};
    for (int i = 0; i < 3; i++) {
        std::shared_ptr<GraphicsImage> image = assets->getIcon(turnSpeedImages[i]);
        _turnSpeeds[i].setFixedSize(image->size());
        _turnSpeeds[i].setCheckedImage(image);
        view()->addChild(&_turnSpeeds[i], {turnSpeedX[i], 262});
        _turnSpeeds[i].clicked().connect(this, [speed = turnSpeeds[i]] {
            engine->config->settings.TurnSpeed.setValue(speed);
        });
    }

    struct Toggle {
        Button *button;
        ConfigEntry<bool> &option;
        std::string_view id;
        std::shared_ptr<GraphicsImage> image;
        Pointi position;
    };
    for (const Toggle &toggle : {Toggle{&_walkSound, engine->config->settings.WalkSound, "GameOptions_WalkSound", assets->getIcon("option01"), {12, 295}},
                                 Toggle{&_showDamage, engine->config->settings.ShowHits, "GameOptions_ShowDamage", assets->getIcon("option02"), {120, 295}},
                                 Toggle{&_alwaysRun, engine->config->settings.AlwaysRun, "GameOptions_AlwaysRun", assets->getIcon("option03"), {12, 317}},
                                 Toggle{&_flipOnExit, engine->config->settings.FlipOnExit, "GameOptions_FlipOnExit", assets->getIcon("option04"), {120, 317}}}) {
        toggle.button->setId(std::string(toggle.id));
        toggle.button->setFixedSize(toggle.image->size());
        toggle.button->setCheckedImage(toggle.image);
        toggle.button->clicked().connect(this, [&option = toggle.option] { option.toggle(); });
        view()->addChild(toggle.button, toggle.position);
    }

    struct Volume {
        Slider *slider;
        std::string_view id;
        ConfigEntry<int> &level;
        int y;
    };
    for (const Volume &volume : {Volume{&_sound, "GameOptions_SoundVolume", engine->config->settings.SoundLevel, 154},
                                 Volume{&_music, "GameOptions_MusicVolume", engine->config->settings.MusicLevel, 208},
                                 Volume{&_voice, "GameOptions_VoiceVolume", engine->config->settings.VoiceLevel, 262}}) {
        Slider &slider = *volume.slider;
        slider.setId(std::string(volume.id));
        slider.setTrack({20, 0, 172, 17});
        slider.setStepWidth(17);
        slider.setMaximum(9);
        slider.setArrows({16, 16}, assets->getIcon("con_ArrL"), {-20, 0}, assets->getIcon("con_ArrR"), {172, 0});
        slider.valueEdited().connect(this, [&slider, &level = volume.level] { level.setValue(slider.value()); });
        view()->addChild(&slider, {235, volume.y});
    }
    _sound.valueEdited().connect(this, [this] {
        pAudioPlayer->SetMasterVolume(_sound.value());
        pAudioPlayer->playExclusiveSound(SOUND_church);
    });
    _music.valueEdited().connect(this, [this] {
        pAudioPlayer->SetMusicVolume(_music.value());
        pAudioPlayer->playSound(SOUND_hurp, SOUND_MODE_MUSIC);
    });
    _voice.valueEdited().connect(this, [this] {
        pAudioPlayer->SetVoiceVolume(_voice.value());
        if (_voice.value() > 0)
            pAudioPlayer->playSound(SOUND_hf445a, SOUND_MODE_SPEECH);
    });

    _return.setId("GameOptions_Return");
    _return.setHint(std::string(localization->str(LSTR_RETURN_TO_GAME)));
    _return.clicked().connect(this, &OptionsScreen::escape);
    _return.setFixedSize({214, 40});
    view()->addChild(&_return, {233, 294});
    _keyBindings.setId("GameOptions_KeyBindings");
    _keyBindings.setActions({INPUT_ACTION_PASS});
    _keyBindings.setFixedSize({214, 40});
    view()->addChild(&_keyBindings, {11, 132});
    _video.setId("GameOptions_Video");
    _video.setActions({INPUT_ACTION_OPEN_OPTIONS});
    _video.setFixedSize({214, 40});
    view()->addChild(&_video, {11, 186});
    _keyBindings.clicked().connect(this, [] { pGUIWindow_CurrentMenu = std::make_unique<KeyBindingsScreen>(); });
    _video.clicked().connect(this, [] { pGUIWindow_CurrentMenu = std::make_unique<VideoOptionsScreen>(); });
    updateWidgets();
}

OptionsScreen::~OptionsScreen() = default;

void OptionsScreen::updateWidgets() {
    const auto &settings = engine->config->settings;
    int turnSpeed = settings.TurnSpeed.value();
    int turnSpeedIndex = turnSpeed == 128 ? 0 : turnSpeed == 64 ? 1 : 2;
    for (int i = 0; i < 3; i++)
        _turnSpeeds[i].setChecked(i == turnSpeedIndex);
    _walkSound.setChecked(settings.WalkSound.value());
    _showDamage.setChecked(settings.ShowHits.value());
    _alwaysRun.setChecked(settings.AlwaysRun.value());
    _flipOnExit.setChecked(settings.FlipOnExit.value());
    _sound.setValue(settings.SoundLevel.value());
    _music.setValue(settings.MusicLevel.value());
    _voice.setValue(settings.VoiceLevel.value());
    for (Slider *slider : {&_sound, &_music, &_voice})
        slider->setThumb(sliderThumb(slider->value()), {2, 0});
}
