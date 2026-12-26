#pragma once

#include "GUI/GUIEnums.h"

class Screen;

/**
 * @return                              The topmost screen whose page takes input, see `Gui::isLive()`, or null.
 */
[[nodiscard]] Screen *activeScreen();

/**
 * @return                              The screen that fills the interface now, see `Screen::showAsRootPage()`, or
 *                                      null.
 */
[[nodiscard]] Screen *baseScreen();

/**
 * @return                              Type of the topmost screen that shows and has one, see
 *                                      `Screen::screenType()`, or `SCREEN_VIDEO` when there is none, like at
 *                                      startup.
 */
[[nodiscard]] ScreenType currentScreenType();

/**
 * Calls `escape()` of the active screen, see `activeScreen()`, for game code that closes whatever is on top.
 */
void escapeTopScreen();
