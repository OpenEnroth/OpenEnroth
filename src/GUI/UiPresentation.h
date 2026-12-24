#pragma once

#include <functional>

#include "Engine/Graphics/Renderer/UiTransform.h"

class Gui;

/**
 * Sets the layout of a screen that fills the window and has no page, like the loading screen and the movies:
 * the whole window when the resizable interface is switched on, 640x480 units centered in the window when not. Has to
 * be called before `BeginScene2D()`.
 */
void updateFullScreenUiPresentation();

/**
 * Background for `presentFrame()`: black.
 */
void drawBlackBackground();

/**
 * Background for `presentFrame()`: whatever the last frame has drawn.
 */
void keepLastFrame();

/**
 * Draws a frame and shows it: brings the widgets up to date, see `Gui::frameStarted()`, lays them out and paints the
 * windows, see `paintWindows()`. A loop calls it once a frame, and so do the handlers that show a frame before something
 * slow, like the Arena's "Please wait" one, see `prepareArenaFight()`.
 *
 * The interface is laid out over the whole window if the resizable interface is switched on, and at 640x480 units
 * centered in the window if not. A screen whose art is only scaled by whole steps, see `GUIWindow::scalesInWholeSteps()`,
 * is laid out over the whole window at a whole scale when the switch is on, and on the pixels of the vanilla layout when
 * not, see `extendedLegacyUiTransform()`. Popups have no page and draw in the layout of the screen under them. With no
 * page to draw, the frame gets the layout of `updateFullScreenUiPresentation()`.
 *
 * @param drawUnder                     Draws what the windows are painted over: the world, or one of the backgrounds
 *                                      above.
 * @param drawOver                      Draws over the windows, like the cursor.
 */
void presentFrame(const std::function<void()> &drawUnder, const std::function<void()> &drawOver = {});

/**
 * @return                              The interface of the program, with the pages of its screens.
 */
[[nodiscard]] Gui &gui();

/**
 * @return                              Where the interface that the mouse is over goes in the window, as of its last
 *                                      layout, or where the frame on screen went when nothing is laid out.
 */
[[nodiscard]] const UiTransform &inputUiTransform();
