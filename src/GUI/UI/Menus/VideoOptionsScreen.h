#pragma once

#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/ImageWidget.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/ListWidget.h"
#include "GUI/Widgets/Slider.h"

#include "MenuScreen.h"

/**
 * Gamma and the 3D view's effects.
 */
class VideoOptionsScreen : public MenuScreen {
 public:
    VideoOptionsScreen();
    virtual ~VideoOptionsScreen() override;

    virtual void updateWidgets() override;

 private:
    /**
     * Shows the 3D view at the current gamma as the preview.
     */
    void updateGammaPreview();

 private:
    Button _return;
    Slider _gamma;
    Button _bloodSplats;
    Button _coloredLights;
    Button _tinting;
    ImageWidget _gammaPreview;
    Label _gammaText;
};
