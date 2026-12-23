#pragma once

#include "Engine/Graphics/Renderer/UiTransform.h"

class Gui;

/**
 * Picks the layout of the frame about to be drawn, and has to be called before `BeginScene2D()`. The tree of the
 * active window is drawn, see `activeWindow()`, laid out over the whole window if the resizable interface is switched
 * on, and at 640x480 units centered in the window if not. A tree whose art is only scaled by whole steps, like
 * Arcomage's, see `Gui::scalesInWholeSteps()`, is laid out over the whole window at a whole scale when the switch is
 * on, and on the pixels of the vanilla layout when not, see `extendedLegacyUiTransform()`. Popups have no tree and
 * draw in the layout of the screen under them. With no tree to draw, the frame gets the layout of
 * `updateFullScreenUiPresentation()`. The widget that the layout brought under the mouse gets the hover, see
 * `Gui::updateHover()`.
 *
 * The loops that draw the ported screens call this: the loop of the game's states, the game's, the Esc menu's, party
 * creation's, the final certificate's, Arcomage's and the box progress bar's over the game screen. The loading screen's
 * and the movies' loops call `updateFullScreenUiPresentation()`. The renderer starts every frame with the vanilla
 * layout.
 */
void updateUiPresentation();

/**
 * Sets the layout of a screen that fills the window and has no widget tree, like the loading screen and the movies:
 * the whole window when the resizable interface is switched on, 640x480 units centered in the window when not. Has to
 * be called before `BeginScene2D()`.
 */
void updateFullScreenUiPresentation();

/**
 * @return                              Tree of the active window, see `activeWindow()`, or null. The mouse, the keys
 *                                      and the hover go to it.
 */
[[nodiscard]] Gui *activeGui();

/**
 * Lays the active window's tree out in the layout it will be drawn in, if it isn't laid out like that already, see
 * `Gui::needsLayout()`. It's called before the platform's events reach the interface, as Qt does the layouts asked for
 * before it delivers input, so that the input that comes ahead of the first frame of a window finds the widgets where
 * that frame draws them.
 */
void layOutActiveGui();

/**
 * @return                              Where the interface that the mouse is over goes in the window: the tree laid out
 *                                      last, see `Gui::laidOut()`, which is the active one when input comes, or the
 *                                      frame on screen when there's none.
 */
[[nodiscard]] const UiTransform &inputUiTransform();
