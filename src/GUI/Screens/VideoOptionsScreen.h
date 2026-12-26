#pragma once

#include "GUI/Toolkit/Button.h"
#include "GUI/Toolkit/ImageWidget.h"
#include "GUI/Toolkit/Label.h"
#include "GUI/Toolkit/ListWidget.h"
#include "GUI/Toolkit/Slider.h"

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
