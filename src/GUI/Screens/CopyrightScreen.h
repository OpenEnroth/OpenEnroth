#pragma once

#include "GUI/Toolkit/FloatingWidget.h"
#include "GUI/Widgets/FullScreenImageWidget.h"
#include "GUI/Widgets/Popup.h"

#include "Screen.h"

/**
 * The main menu's painting with the copyright over it, shown while the game's data loads.
 */
class CopyrightScreen : public Screen {
 public:
    CopyrightScreen();
    virtual ~CopyrightScreen() override;

 private:
    FullScreenImageWidget _painting;
    FloatingWidget _overArt;
    Popup _popup;
};
