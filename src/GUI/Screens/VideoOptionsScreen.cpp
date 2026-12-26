#include "VideoOptionsScreen.h"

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

#include "GUI/GUIEnums.h"
#include "GUI/Toolkit/Gui.h"
#include "GUI/Widgets/ItemGrid.h"

#include "Io/Mouse.h"

#include "Library/Color/ColorTable.h"

#include "Media/Audio/AudioPlayer.h"

#include "CharacterScreen.h"
#include "GameScreen.h"
#include "OptionBindings.h"
#include "OptionsScreen.h"

static constexpr Color ui_gamemenu_video_gamma_title_color = colorTable.PaleCanary;

static std::shared_ptr<GraphicsImage> game_ui_menu_options_video_background;
static std::shared_ptr<GraphicsImage> game_ui_menu_options_video_bloodsplats;
static std::shared_ptr<GraphicsImage> game_ui_menu_options_video_coloredlights;
static std::shared_ptr<GraphicsImage> game_ui_menu_options_video_tinting;
static std::array<std::shared_ptr<GraphicsImage>, 10> game_ui_menu_options_video_gamma_positions;

VideoOptionsScreen::VideoOptionsScreen() {
    setScreenType(SCREEN_VIDEO_OPTIONS);
    // -------------------------------------
    // GameMenuUI_OptionsVideo_Load --- part
    game_ui_menu_options_video_background = assets->getIcon("optvid");
    game_ui_menu_options_video_bloodsplats = assets->getIcon("opvdH-bs");
    game_ui_menu_options_video_coloredlights = assets->getIcon("opvdH-cl");
    game_ui_menu_options_video_tinting = assets->getIcon("opvdH-tn");

    game_ui_menu_options_video_gamma_positions[0] = assets->getIcon("convol10");
    game_ui_menu_options_video_gamma_positions[1] = assets->getIcon("convol20");
    game_ui_menu_options_video_gamma_positions[2] = assets->getIcon("convol30");
    game_ui_menu_options_video_gamma_positions[3] = assets->getIcon("convol40");
    game_ui_menu_options_video_gamma_positions[4] = assets->getIcon("convol50");
    game_ui_menu_options_video_gamma_positions[5] = assets->getIcon("convol60");
    game_ui_menu_options_video_gamma_positions[6] = assets->getIcon("convol70");
    game_ui_menu_options_video_gamma_positions[7] = assets->getIcon("convol80");
    game_ui_menu_options_video_gamma_positions[8] = assets->getIcon("convol90");
    game_ui_menu_options_video_gamma_positions[9] = assets->getIcon("convol00");
    view()->setBackground(game_ui_menu_options_video_background);

    _return.setId("VideoOptions_Return");
    _return.clicked().connect(this, &VideoOptionsScreen::escape);
    _return.setFixedSize({214, 40});
    view()->addChild(&_return, {233, 294});

    _gamma.setId("VideoOptions_Gamma");
    _gamma.setTrack({21, 0, 170, 17});
    _gamma.setStepWidth(17);
    _gamma.setMaximum(9);
    _gamma.setArrows({17, 17}, options_menu_skin.uTextureID_ArrowLeft, {-21, 1}, options_menu_skin.uTextureID_ArrowRight, {171, 1});
    bindSlider(this, &_gamma, engine->config->graphics.Gamma);
    view()->addChild(&_gamma, {13, 152});
    _gamma.valueEdited().connect(this, [this] {
        pAudioPlayer->playUISound(SOUND_ClickMovingSelector);
        updateGammaPreview();
    });

    struct Toggle {
        Button *button;
        std::string_view id;
        const std::shared_ptr<GraphicsImage> &image;
        int y;
    };
    for (const Toggle &toggle : {Toggle{&_bloodSplats, "VideoOptions_BloodSplats", game_ui_menu_options_video_bloodsplats, 272},
                                 Toggle{&_coloredLights, "VideoOptions_ColoredLights", game_ui_menu_options_video_coloredlights, 294},
                                 Toggle{&_tinting, "VideoOptions_Tinting", game_ui_menu_options_video_tinting, 316}}) {
        toggle.button->setId(std::string(toggle.id));
        toggle.button->setFixedSize({214, 18});
        toggle.button->setCheckedImage(toggle.image, {1, 1}); // The art of an effect that's on sits a pixel inside.
        view()->addChild(toggle.button, {11, toggle.y});
    }
    bindToggle(this, &_bloodSplats, engine->config->graphics.BloodSplats);
    bindToggle(this, &_coloredLights, engine->config->graphics.ColoredLights);
    bindToggle(this, &_tinting, engine->config->graphics.Tinting);

    view()->addChild(&_gammaPreview, {266, 161});

    _gammaText.setFont(assets->pFontSmallnum.get());
    _gammaText.setWordWrap(true);
    _gammaText.setFixedWidth(211);
    _gammaText.setAlignment(LABEL_ALIGN_CENTER);
    _gammaText.setColor(ui_gamemenu_video_gamma_title_color);
    _gammaText.setText(localization->str(LSTR_GAMMA_CONTROLS_THE_RELATIVE_BRIGHTNESS));
    view()->addChild(&_gammaText, {14, 182});

    updateGammaPreview();
    updateWidgets();
}

VideoOptionsScreen::~VideoOptionsScreen() = default;

//----- (00414D9A) --------------------------------------------------------
void VideoOptionsScreen::updateWidgets() {
    _gamma.setThumb(game_ui_menu_options_video_gamma_positions[_gamma.value()], {0, 2});
}

void VideoOptionsScreen::updateGammaPreview() {
    _gammaPreview.setImage(GraphicsImage::Create(render->MakeViewportScreenshot(155, 117)));
}
