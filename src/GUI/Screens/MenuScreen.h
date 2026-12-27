#pragma once

#include <functional>
#include <memory>

#include "GUI/Toolkit/Shortcut.h"
#include "GUI/Widgets/ViewPanelWidget.h"

#include "Screen.h"

enum class MenuPlace {
    MENU_OVER_GAME, // In the middle of the 3D view.
    MENU_ALONE, // Instead of the game screen, for the main menu.
};
using enum MenuPlace;

/**
 * The Esc menu or one of its pages, or the main menu's load menu. It's modal over the whole game screen, so nothing of
 * that acts under it, and the world waits while it's open, see `PlayingState::update()`.
 */
class MenuScreen : public Screen {
 public:
    /**
     * @param place                     Where the page shows.
     */
    explicit MenuScreen(MenuPlace place = MENU_OVER_GAME);
    virtual ~MenuScreen() override;

    /**
     * Goes back to the menu itself.
     */
    virtual void escape() override;

    /**
     * Closes the Esc menu.
     *
     * @param action                    What the menu is left for, like going back to the game or loading another one.
     *                                  Called right before the page closes.
     */
    void leaveMenu(const std::function<void()> &action);

    /**
     * Loads the last quick save and closes the page, when there is one to load.
     */
    virtual void quickLoad();

 protected:
    /**
     * @return                          Panel of the page in the middle of the 3D view, see `ViewPanelWidget::center()`,
     *                                  for a page over the game.
     */
    [[nodiscard]] CanvasWidget *view() {
        return _viewPanel.center();
    }

    /**
     * @param level                     Level from 0 to 9.
     * @return                          Thumb that a slider for ten levels has at that one.
     */
    [[nodiscard]] static std::shared_ptr<GraphicsImage> sliderThumb(int level);

 private:
    ViewPanelWidget _viewPanel;
    Shortcut _quickLoad{page()};
};
