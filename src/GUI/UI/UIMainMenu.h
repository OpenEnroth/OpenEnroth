#pragma once

#include <array>
#include <memory>
#include <utility>

#include "GUI/GUIWindow.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/Gui.h"

#include "Library/Layout/LeafBox.h"

/**
 * Main menu in the resizable interface. The painting fills the window at whatever factor fits, and the sword with its
 * buttons is drawn at the interface scale where the painting has it.
 */
class MainMenuGui : public Gui {
 public:
    /**
     * @param buttons                   The menu's buttons, top to bottom, at their vanilla places.
     * @param hoverImages               Image of each button with the mouse over it.
     */
    MainMenuGui(std::array<GUIButton *, 4> buttons, std::array<std::shared_ptr<GraphicsImage>, 4> hoverImages);
    virtual ~MainMenuGui() override;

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
    GridLayout _swordGrid;
    LeafBox _swordBox;
    std::array<Button, 4> _buttons;
};

class GUIWindow_MainMenu : public GUIWindow {
 public:
    GUIWindow_MainMenu();
    virtual ~GUIWindow_MainMenu();

    virtual void Update() override;

    virtual Gui *gui() override;

    void processMessage(UIMessageType messageType);

 protected:
    GUIButton *pBtnExit = nullptr;
    GUIButton *pBtnCredits = nullptr;
    GUIButton *pBtnLoad = nullptr;
    GUIButton *pBtnNew = nullptr;

    std::shared_ptr<GraphicsImage> main_menu_background;

    std::shared_ptr<GraphicsImage> ui_mainmenu_new;
    std::shared_ptr<GraphicsImage> ui_mainmenu_load;
    std::shared_ptr<GraphicsImage> ui_mainmenu_credits;
    std::shared_ptr<GraphicsImage> ui_mainmenu_exit;

 private:
    std::unique_ptr<MainMenuGui> _gui;
};
