#pragma once

#include <memory>

#include "GUI/Toolkit/Button.h"
#include "GUI/Toolkit/CanvasWidget.h"
#include "GUI/Toolkit/FloatingWidget.h"
#include "GUI/Toolkit/ImageWidget.h"
#include "GUI/Toolkit/Shortcut.h"
#include "GUI/Widgets/FullScreenImageWidget.h"

#include "Library/Geometry/Rect.h"
#include "Library/Signals/Signal.h"

#include "Screen.h"

/**
 * Main menu. The painting fills the interface's area at whatever factor fits, and the sword with its buttons is drawn
 * at the interface scale where the painting has it.
 */
class MainMenuScreen : public Screen {
 public:
    MainMenuScreen();
    virtual ~MainMenuScreen() override;

    virtual void updateWidgets() override;

    [[nodiscard]] Button *newGameButton() {
        return &_newGame;
    }

    [[nodiscard]] Button *loadGameButton() {
        return &_loadGame;
    }

    [[nodiscard]] Button *creditsButton() {
        return &_credits;
    }

    [[nodiscard]] Button *exitButton() {
        return &_exit;
    }

    /**
     * @return                          Signal of the quick load key. Whoever opens the menu does the loading.
     */
    [[nodiscard]] SignalView<> &quickLoadRequested() {
        return _quickLoadRequested;
    }

 private:
    std::shared_ptr<GraphicsImage> _title; // The painting with the sword and the buttons, as vanilla shows it.
    std::shared_ptr<GraphicsImage> _painting; // The same painting without them.
    Recti _swordRect; // Where the sword is in the title, in title pixels.
    FullScreenImageWidget _background; // `_title` at a factor of 1, `_painting` at any other.
    FloatingWidget _overArt;
    CanvasWidget _swordPanel; // The sword, with the buttons where they are painted on it.
    ImageWidget _sword; // The difference of the two, cropped to `_swordRect`.
    Button _newGame;
    Button _loadGame;
    Button _credits;
    Button _exit;
    Shortcut _quickLoad{page()};
    Signal<> _quickLoadRequested;
};
