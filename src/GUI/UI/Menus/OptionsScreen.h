#pragma once

#include <array>
#include <memory>

#include "GUI/UI/GameScreen/GameScreen.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/ImageWidget.h"
#include "GUI/Widgets/ListWidget.h"
#include "GUI/Widgets/Slider.h"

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

struct OptionsMenuSkin {
    std::shared_ptr<GraphicsImage> uTextureID_Background;                 // 507C60
    std::shared_ptr<GraphicsImage> uTextureID_TurnSpeed[3];               // 507C64
    std::shared_ptr<GraphicsImage> uTextureID_ArrowLeft;                  // 507C70
    std::shared_ptr<GraphicsImage> uTextureID_ArrowRight;                 // 507C74
    std::shared_ptr<GraphicsImage> uTextureID_FlipOnExit;                 // 507C84
    std::shared_ptr<GraphicsImage> uTextureID_SoundLevels[10];            // 507C88
    std::shared_ptr<GraphicsImage> uTextureID_AlwaysRun;                  // 507CB0
    std::shared_ptr<GraphicsImage> uTextureID_WalkSound;                  // 507CB4
    std::shared_ptr<GraphicsImage> uTextureID_ShowDamage;                 // 507CB8
};
extern OptionsMenuSkin options_menu_skin;  // 507C60
