#include "VideoOptionsScreen.h"

#include <memory>
#include <string>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Localization.h"

#include "GUI/GUIEnums.h"

#include "Library/Color/ColorTable.h"

#include "Media/Audio/AudioPlayer.h"

static constexpr Color ui_gamemenu_video_gamma_title_color = colorTable.PaleCanary;

VideoOptionsScreen::VideoOptionsScreen() {
    setScreenType(SCREEN_VIDEO_OPTIONS);
    view()->setBackground(assets->getIcon("optvid"));

    _return.setId("VideoOptions_Return");
    _return.clicked().connect(this, &VideoOptionsScreen::escape);
    _return.setFixedSize({214, 40});
    view()->addChild(&_return, {233, 294});

    _gamma.setId("VideoOptions_Gamma");
    _gamma.setTrack({21, 0, 170, 17});
    _gamma.setStepWidth(17);
    _gamma.setMaximum(9);
    _gamma.setArrows({17, 17}, assets->getIcon("con_ArrL"), {-21, 1}, assets->getIcon("con_ArrR"), {171, 1});
    view()->addChild(&_gamma, {13, 152});
    _gamma.valueEdited().connect(this, [this] {
        engine->config->graphics.Gamma.setValue(_gamma.value());
        pAudioPlayer->playUISound(SOUND_ClickMovingSelector);
        updateGammaPreview();
    });

    struct Toggle {
        Button *button;
        ConfigEntry<bool> &option;
        std::string_view id;
        std::shared_ptr<GraphicsImage> image;
        int y;
    };
    for (const Toggle &toggle : {Toggle{&_bloodSplats, engine->config->graphics.BloodSplats, "VideoOptions_BloodSplats", assets->getIcon("opvdH-bs"), 272},
                                 Toggle{&_coloredLights, engine->config->graphics.ColoredLights, "VideoOptions_ColoredLights", assets->getIcon("opvdH-cl"), 294},
                                 Toggle{&_tinting, engine->config->graphics.Tinting, "VideoOptions_Tinting", assets->getIcon("opvdH-tn"), 316}}) {
        toggle.button->setId(std::string(toggle.id));
        toggle.button->setFixedSize({214, 18});
        toggle.button->setCheckedImage(toggle.image, {1, 1}); // The art of an effect that's on sits a pixel inside.
        toggle.button->clicked().connect(this, [&option = toggle.option] { option.toggle(); });
        view()->addChild(toggle.button, {11, toggle.y});
    }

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
    const auto &graphics = engine->config->graphics;
    _bloodSplats.setChecked(graphics.BloodSplats.value());
    _coloredLights.setChecked(graphics.ColoredLights.value());
    _tinting.setChecked(graphics.Tinting.value());
    _gamma.setValue(graphics.Gamma.value());
    _gamma.setThumb(sliderThumb(_gamma.value()), {0, 2});
}

void VideoOptionsScreen::updateGammaPreview() {
    _gammaPreview.setImage(GraphicsImage::Create(render->MakeViewportScreenshot(155, 117)));
}
