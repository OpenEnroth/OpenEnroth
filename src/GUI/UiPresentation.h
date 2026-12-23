#pragma once

#include <functional>

#include "Engine/Graphics/Renderer/UiTransform.h"

class Gui;

/**
 * Brings the widgets up to date for the frame about to be drawn and picks its layout. Has to be called before
 * `BeginScene2D()`. The tree of the active window is drawn, see `activeWindow()`, laid out over the whole window if the
 * resizable interface is switched on, and at 640x480 units centered in the window if not. A tree whose art is only
 * scaled by whole steps, like Arcomage's, see `Gui::scalesInWholeSteps()`, is laid out over the whole window at a whole
 * scale when the switch is on, and on the pixels of the vanilla layout when not, see `extendedLegacyUiTransform()`.
 * Popups have no tree and draw in the layout of the screen under them. With no tree to draw, the frame gets the layout
 * of `updateFullScreenUiPresentation()`. The widget that is under the mouse now gets the hover, see
 * `Gui::updateHover()`.
 *
 * `presentFrame()` calls this, and so do the Arena's "Please wait" frame, see `prepareArenaFight()`, and the "Reading..."
 * one, see `GUIWindow_SaveLoad::showReading()`. The loading screen's and the movies' loops call
 * `updateFullScreenUiPresentation()`. The renderer starts every frame with the vanilla layout.
 */
void updateUiPresentation();

/**
 * Sets the layout of a screen that fills the window and has no widget tree, like the loading screen and the movies:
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
 * Draws a frame and shows it: brings the interface up to date, see `updateUiPresentation()`, and paints the windows,
 * see `paintWindows()`. A loop calls it once a frame.
 *
 * @param drawUnder                     Draws what the windows are painted over: the world, or one of the backgrounds
 *                                      above.
 * @param drawOver                      Draws over the windows, like the cursor.
 */
void presentFrame(const std::function<void()> &drawUnder, const std::function<void()> &drawOver = {});

/**
 * @return                              Tree of the active window, see `activeWindow()`, or null. The mouse, the keys
 *                                      and the hover go to it.
 */
[[nodiscard]] Gui *activeGui();

/**
 * Lays the active window's tree out in the layout it will be drawn in and updates the hover, unless the tree is laid
 * out like that already, see `Gui::needsLayout()`.
 */
void layOutActiveGui();

/**
 * @return                              Where the interface that the mouse is over goes in the window: the tree laid out
 *                                      last, see `Gui::laidOut()`, which is the active one when input comes, or the
 *                                      frame on screen when there's none.
 */
[[nodiscard]] const UiTransform &inputUiTransform();
