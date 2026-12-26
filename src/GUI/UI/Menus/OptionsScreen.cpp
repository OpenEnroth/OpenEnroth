#include "OptionsScreen.h"

#include <array>
#include <cassert>
#include <memory>
#include <string>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Localization.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/Character/CharacterScreen.h"
#include "GUI/UI/Character/ItemGrid.h"
#include "GUI/UI/GameScreen/GameScreen.h"
#include "GUI/UI/GameScreen/GameUi.h"

#include "Io/Mouse.h"

#include "Media/Audio/AudioPlayer.h"

#include "GameMenuScreen.h"
#include "KeyBindingsScreen.h"
#include "OptionBindings.h"
#include "VideoOptionsScreen.h"

OptionsMenuSkin options_menu_skin;  // 507C60

OptionsScreen::OptionsScreen() {
    setScreenType(SCREEN_OPTIONS);
    options_menu_skin.uTextureID_Background = assets->getIcon("ControlBG");
    options_menu_skin.uTextureID_TurnSpeed[2] = assets->getIcon("con_16x");
    options_menu_skin.uTextureID_TurnSpeed[1] = assets->getIcon("con_32x");
    options_menu_skin.uTextureID_TurnSpeed[0] = assets->getIcon("con_Smoo");
    options_menu_skin.uTextureID_ArrowLeft = assets->getIcon("con_ArrL");
    options_menu_skin.uTextureID_ArrowRight = assets->getIcon("con_ArrR");
    options_menu_skin.uTextureID_SoundLevels[0] = assets->getIcon("convol10");
    options_menu_skin.uTextureID_SoundLevels[1] = assets->getIcon("convol20");
    options_menu_skin.uTextureID_SoundLevels[2] = assets->getIcon("convol30");
    options_menu_skin.uTextureID_SoundLevels[3] = assets->getIcon("convol40");
    options_menu_skin.uTextureID_SoundLevels[4] = assets->getIcon("convol50");
    options_menu_skin.uTextureID_SoundLevels[5] = assets->getIcon("convol60");
    options_menu_skin.uTextureID_SoundLevels[6] = assets->getIcon("convol70");
    options_menu_skin.uTextureID_SoundLevels[7] = assets->getIcon("convol80");
    options_menu_skin.uTextureID_SoundLevels[8] = assets->getIcon("convol90");
    options_menu_skin.uTextureID_SoundLevels[9] = assets->getIcon("convol00");
    options_menu_skin.uTextureID_FlipOnExit = assets->getIcon("option04");
    options_menu_skin.uTextureID_AlwaysRun = assets->getIcon("option03");
    options_menu_skin.uTextureID_ShowDamage = assets->getIcon("option02");
    options_menu_skin.uTextureID_WalkSound = assets->getIcon("option01");

    view()->setBackground(game_ui_menu_options);
    _background.setImage(options_menu_skin.uTextureID_Background);
    view()->addChild(&_background, {0, 124});

    std::array<int, 3> turnSpeeds = {128, 64, 0};
    std::array<int, 3> turnSpeedX = {14, 85, 156};
    for (int i = 0; i < 3; i++) {
        _turnSpeeds[i].setFixedSize(options_menu_skin.uTextureID_TurnSpeed[2 - i]->size());
        _turnSpeeds[i].setCheckedImage(options_menu_skin.uTextureID_TurnSpeed[2 - i]);
        view()->addChild(&_turnSpeeds[i], {turnSpeedX[i], 262});
        _turnSpeeds[i].clicked().connect(this, [speed = turnSpeeds[i]] {
            engine->config->settings.TurnSpeed.setValue(speed);
        });
    }
    auto checkTurnSpeed = [this](int speed) {
        int selected = speed == 128 ? 0 : speed == 64 ? 1 : 2;
        for (int i = 0; i < 3; i++)
            _turnSpeeds[i].setChecked(i == selected);
    };
    checkTurnSpeed(engine->config->settings.TurnSpeed.value());
    engine->config->settings.TurnSpeed.changed().connect(this, [checkTurnSpeed] {
        checkTurnSpeed(engine->config->settings.TurnSpeed.value());
    });

    struct Toggle {
        Button *button;
        std::string_view id;
        const std::shared_ptr<GraphicsImage> &image;
        Pointi position;
    };
    for (const Toggle &toggle : {Toggle{&_walkSound, "GameOptions_WalkSound", options_menu_skin.uTextureID_WalkSound, {12, 295}},
                                 Toggle{&_showDamage, "GameOptions_ShowDamage", options_menu_skin.uTextureID_ShowDamage, {120, 295}},
                                 Toggle{&_alwaysRun, "GameOptions_AlwaysRun", options_menu_skin.uTextureID_AlwaysRun, {12, 317}},
                                 Toggle{&_flipOnExit, "GameOptions_FlipOnExit", options_menu_skin.uTextureID_FlipOnExit, {120, 317}}}) {
        toggle.button->setId(std::string(toggle.id));
        toggle.button->setFixedSize(toggle.image->size());
        toggle.button->setCheckedImage(toggle.image);
        view()->addChild(toggle.button, toggle.position);
    }
    bindToggle(this, &_walkSound, engine->config->settings.WalkSound);
    bindToggle(this, &_showDamage, engine->config->settings.ShowHits);
    bindToggle(this, &_alwaysRun, engine->config->settings.AlwaysRun);
    bindToggle(this, &_flipOnExit, engine->config->settings.FlipOnExit);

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
        slider.setArrows({16, 16}, options_menu_skin.uTextureID_ArrowLeft, {-20, 0}, options_menu_skin.uTextureID_ArrowRight, {172, 0});
        bindSlider(this, &slider, volume.level);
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
    _keyBindings.clicked().connect(this, [] { showMenuPage(std::make_unique<KeyBindingsScreen>()); });
    _video.clicked().connect(this, [] { showMenuPage(std::make_unique<VideoOptionsScreen>()); });
    updateWidgets();
}

OptionsScreen::~OptionsScreen() = default;

void OptionsScreen::updateWidgets() {
    for (Slider *slider : {&_sound, &_music, &_voice})
        slider->setThumb(options_menu_skin.uTextureID_SoundLevels[slider->value()], {2, 0});
}
