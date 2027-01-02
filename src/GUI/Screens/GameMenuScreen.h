#pragma once

#include <functional>

#include "Engine/Localization.h"

#include "GUI/Toolkit/Button.h"
#include "GUI/Toolkit/ListWidget.h"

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
     * Goes back to the game.
     */
    virtual void escape() override;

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
     * Leaves the menu for a button whose first click asks for a second one, or asks for that.
     *
     * @param confirmation              The button.
     * @param question                  Status bar text that asks.
     * @param action                    What the menu is left for, see `leaveMenu()`.
     */
    void confirm(Confirmation confirmation, LstrId question, const std::function<void()> &action);

 private:
    Confirmation _confirmation = CONFIRM_NONE;
    ListWidget _buttons;
    Button _newGame;
    Button _saveGame;
    Button _loadGame;
    Button _controls;
    Button _quit;
    Button _resume;
};
