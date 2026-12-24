#pragma once

#include <memory>
#include <utility>

#include "GUI/GUIWindow.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/Shortcut.h"

#include "Library/Signals/Signal.h"

/**
 * Main menu. The painting fills the interface's area at whatever factor fits, and the sword with its buttons is drawn
 * at the interface scale where the painting has it.
 */
class GUIWindow_MainMenu : public GUIWindow {
 public:
    GUIWindow_MainMenu();
    virtual ~GUIWindow_MainMenu() override;

    virtual void paint() override;

    [[nodiscard]] Button &newGameButton() {
        return _newGame;
    }

    [[nodiscard]] Button &loadGameButton() {
        return _loadGame;
    }

    [[nodiscard]] Button &creditsButton() {
        return _credits;
    }

    [[nodiscard]] Button &exitButton() {
        return _exit;
    }

    /**
     * @return                          Signal of the quick load key, emitted where the frame runs deferred calls.
     *                                  Whoever opens the menu does the loading.
     */
    [[nodiscard]] SignalView<> quickLoadRequested() {
        return _quickLoadRequested.view();
    }

 private:
    std::shared_ptr<GraphicsImage> _title; // The painting with the sword and the buttons, as vanilla shows it.
    std::shared_ptr<GraphicsImage> _painting; // The same painting without them.
    std::unique_ptr<GraphicsImage> _sword; // The difference of the two, cropped to `_swordRect`.
    Recti _swordRect; // Where the sword is in the title, in title pixels.
    CanvasPanel _swordPanel; // The sword, with the buttons where they are painted on it.
    Button _newGame;
    Button _loadGame;
    Button _credits;
    Button _exit;
    Shortcut _quickLoad{layer()};
    Signal<> _quickLoadRequested{this, SIGNAL_DELIVERY_DEFERRED_INPUT};
};
