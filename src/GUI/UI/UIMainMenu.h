#pragma once

#include <memory>
#include <utility>

#include "GUI/GUIWindow.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/CanvasPanel.h"

#include "Library/Signals/Signal.h"

/**
 * Main menu. The painting fills the interface's area at whatever factor fits, and the sword with its buttons is drawn
 * at the interface scale where the painting has it.
 */
class MainMenuGui : public Gui {
 public:
    /**
     * @param window                    Window of the main menu, the screen's.
     */
    explicit MainMenuGui(WidgetWindow *window);
    virtual ~MainMenuGui() override;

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
     * Paints what the buttons go on. It's drawn in window pixels, which no widget does.
     */
    void paintPainting();

 protected:
    virtual void prepareLayout(Sizei size) override;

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
};

class GUIWindow_MainMenu : public GUIWindow {
 public:
    GUIWindow_MainMenu();
    virtual ~GUIWindow_MainMenu() override;

    virtual void paint() override;

    /**
     * Emits `quickLoadRequested()` for the quick load key.
     *
     * @param event                     The press.
     * @return                          Whether the key was handled.
     */
    virtual bool keyPressEvent(const WidgetKeyEvent &event) override;

    [[nodiscard]] MainMenuGui &mainMenu() {
        return *_gui;
    }

    /**
     * @return                          Signal of the quick load key, emitted where the frame runs deferred calls.
     *                                  Whoever opens the menu does the loading.
     */
    [[nodiscard]] SignalView<> quickLoadRequested() {
        return _quickLoadRequested.view();
    }

 private:
    std::unique_ptr<MainMenuGui> _gui;
    Signal<> _quickLoadRequested{this, SIGNAL_DELIVERY_DEFERRED_INPUT};
};
