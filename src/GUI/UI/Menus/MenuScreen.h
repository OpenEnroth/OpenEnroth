#pragma once

#include <functional>

#include "GUI/Screen/Screen.h"
#include "GUI/UI/GameScreen/ViewPanelWidget.h"
#include "GUI/Widgets/Shortcut.h"

#include "Library/Signals/Signal.h"

enum class GameMenuPlace {
    GAME_MENU_OVER_GAME, // In the middle of the 3D view.
    GAME_MENU_ALONE, // Instead of the game screen, for the main menu.
};
using enum GameMenuPlace;

/**
 * The Esc menu or one of its pages, or the main menu's load menu. It's modal over the whole game screen, so nothing of
 * that acts under it, and the world waits while it's open, see `PlayingState::update()`.
 */
class MenuScreen : public Screen {
 public:
    /**
     * @param place                     Where the page shows.
     */
    explicit MenuScreen(GameMenuPlace place = GAME_MENU_OVER_GAME);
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
     * @return                          Signal of the quick load key. Whoever opens the page does the loading.
     */
    [[nodiscard]] SignalView<> &quickLoadRequested() {
        return _quickLoadRequested;
    }

 protected:
    /**
     * @return                          Panel of the page in the middle of the 3D view, see `ViewPanelWidget::center()`,
     *                                  for a page over the game.
     */
    [[nodiscard]] CanvasWidget *view() {
        return _viewPanel.center();
    }

 private:
    ViewPanelWidget _viewPanel;
    Shortcut _quickLoad{page()};
    Signal<> _quickLoadRequested;
};
