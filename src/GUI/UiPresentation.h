#pragma once

#include <functional>

class Gui;
class PopupFilter;

/**
 * Draws a frame and shows it: brings the widgets up to date, see `Gui::updating()`, lays them out over the window,
 * draws the world if the 3D view shows any of it, and paints the windows over it, see `paintWindows()`. The main loop
 * calls it once a frame, and so does a handler that shows a frame before something slow, like the Arena's "Please wait"
 * one, see `prepareArenaFight()`.
 */
void presentFrame();

/**
 * Draws a frame like `presentFrame()`, but over what the last one has drawn instead of the world, and without a cursor.
 * It's for the frames shown while something loads.
 *
 * @param drawOver                      Draws over the windows.
 */
void presentOverLastFrame(const std::function<void()> &drawOver = {});

/**
 * @return                              The interface of the program, with the pages of its screens. The program makes it
 *                                      before the first screen, see `GameStarter`.
 */
[[nodiscard]] Gui *gui();

/**
 * @param gui                           The interface that `gui()` returns from now on, or null.
 */
void setGui(Gui *gui);

/**
 * @return                              The popups of the right mouse button. The program makes them with `gui()`.
 */
[[nodiscard]] PopupFilter *popupFilter();

/**
 * @param popupFilter                   The popups that `popupFilter()` returns from now on, or null.
 */
void setPopupFilter(PopupFilter *popupFilter);
