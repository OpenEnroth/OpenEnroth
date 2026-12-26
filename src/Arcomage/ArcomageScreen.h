#pragma once

#include "GUI/Screen/Screen.h"
#include "GUI/Widgets/GuiTimer.h"

#include "ArcomageWidget.h"

/**
 * Screen of a game of Arcomage, the board over the tavern, from the tavern's Play to the end of the game. It plays the
 * game a step at a time, 32 a second, see `ArcomageGame::step()`.
 */
class ArcomageScreen : public Screen {
 public:
    ArcomageScreen();
    virtual ~ArcomageScreen() override;

    virtual void close() override;

 private:
    ArcomageWidget _board;
    GuiTimer _stepTimer{page()};
};
