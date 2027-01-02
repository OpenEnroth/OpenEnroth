#pragma once

#include <array>

#include "GUI/Toolkit/Button.h"
#include "GUI/Toolkit/ImageWidget.h"
#include "GUI/Toolkit/Slider.h"

#include "MenuScreen.h"

/**
 * The game's sound, turning and walking options.
 */
class OptionsScreen : public MenuScreen {
 public:
    OptionsScreen();
    virtual ~OptionsScreen() override;

    virtual void updateWidgets() override;

 private:
    ImageWidget _background;
    std::array<Button, 3> _turnSpeeds; // 16x, 32x and smooth.
    Button _walkSound;
    Button _showDamage;
    Button _alwaysRun;
    Button _flipOnExit;
    Slider _sound;
    Slider _music;
    Slider _voice;
    Button _return;
    Button _keyBindings;
    Button _video;
};
