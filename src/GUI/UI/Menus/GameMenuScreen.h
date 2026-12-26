#pragma once

#include <memory>

#include "Engine/Localization.h"

#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/ListWidget.h"

#include "Library/Signals/Signal.h"

#include "MenuScreen.h"

/**
 * Shows the Esc menu itself, in place of its page that's open, like the options, if there's one.
 */
void showGameMenu();

/**
 * The menu that Esc opens over the game.
 */
class GameMenuScreen : public MenuScreen {
 public:
    GameMenuScreen();
    virtual ~GameMenuScreen() override;

    /**
     * Emits `resumeRequested()`.
     */
    virtual void escape() override;

    /**
     * @return                          Signal for Escape and for the button that goes back to the game. Whoever opens
     *                                  the menu closes it.
     */
    [[nodiscard]] SignalView<> &resumeRequested() {
        return _resumeRequested;
    }

    /**
     * @return                          Signal for the second click on New Game, which confirms the first one.
     */
    [[nodiscard]] SignalView<> &newGameRequested() {
        return _newGameRequested;
    }

    /**
     * @return                          Signal for the second click on Quit, which confirms the first one.
     */
    [[nodiscard]] SignalView<> &quitRequested() {
        return _quitRequested;
    }

 private:
    /**
     * The button whose next click acts. The first click on New Game or Quit only asks for a second one.
     */
    enum class Confirmation {
        CONFIRM_NONE,
        CONFIRM_NEW_GAME,
        CONFIRM_QUIT,
    };
    using enum Confirmation;

    /**
     * Emits the signal of a button whose first click asks for a second one, or asks for that.
     *
     * @param confirmation              The button.
     * @param question                  Status bar text that asks.
     * @param confirmed                 Signal of the button.
     */
    void confirm(Confirmation confirmation, LstrId question, Signal<> *confirmed);

 private:
    Confirmation _confirmation = CONFIRM_NONE;
    ListWidget _buttons;
    Button _newGame;
    Button _saveGame;
    Button _loadGame;
    Button _controls;
    Button _quit;
    Button _resume;
    Signal<> _resumeRequested;
    Signal<> _newGameRequested;
    Signal<> _quitRequested;
};

/**
 * Shows a page of the Esc menu in place of the one that's open.
 *
 * @param page                          Page to show.
 */
void showMenuPage(std::unique_ptr<MenuScreen> page);
