#pragma once

#include <array>
#include <memory>
#include <span>
#include <utility>

#include "GUI/GUIWindow.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/Panel.h"


/**
 * Main menu in the resizable interface. The painting fills the window at whatever factor fits, and the sword with its
 * buttons is drawn at the interface scale where the painting has it.
 */
class MainMenuGui : public Gui {
 public:
    MainMenuGui();
    virtual ~MainMenuGui() override;

    /**
     * @return                          The menu's buttons, top to bottom.
     */
    [[nodiscard]] std::span<Button> buttons() {
        return _buttons;
    }

    /**
     * Draws the screen. The painting is drawn in window pixels, which no widget does.
     */
    void draw();

 protected:
    virtual void prepareLayout(Sizei size) override;

 private:
    /**
     * @return                          Rectangle of the painting in window pixels, and the factor it is scaled by.
     *                                  When that factor is the interface scale, the rectangle is on whole units.
     */
    [[nodiscard]] std::pair<Recti, float> paintingRect() const;

 private:
    std::shared_ptr<GraphicsImage> _title; // The painting with the sword and the buttons, as vanilla shows it.
    std::shared_ptr<GraphicsImage> _painting; // The same painting without them.
    std::unique_ptr<GraphicsImage> _sword; // The difference of the two, cropped to `_swordRect`.
    Recti _swordRect; // Where the sword is in the title, in title pixels.
    CanvasPanel _swordPanel; // The sword, with the buttons where they are painted on it.
    std::array<Button, 4> _buttons;
};

class GUIWindow_MainMenu : public GUIWindow {
 public:
    GUIWindow_MainMenu();
    virtual ~GUIWindow_MainMenu() override;

    virtual void Update() override;
    virtual Gui *gui() override;

    /**
     * Plays the click sound of a menu button.
     *
     * @param messageType               Message being handled.
     */
    void processMessage(UIMessageType messageType);

 private:
    std::unique_ptr<MainMenuGui> _gui;
};
