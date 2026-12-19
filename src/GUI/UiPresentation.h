#pragma once

/**
 * Picks the layout of the frame about to be drawn, and has to be called before `BeginScene2D()`. The tree of the
 * topmost window that has one is drawn, laid out over the whole window if the resizable interface is switched on, and
 * at 640x480 units centered in the window if not. Popups have no tree and draw in the layout of the screen under them.
 * With no tree to draw, the frame gets the layout of `updateFullScreenUiPresentation()`.
 *
 * The loops that draw the ported screens call this: the loop of the game's states, the game's, the Esc menu's, party
 * creation's, the final certificate's and the box progress bar's over the game screen. The loading screen's and the
 * movies' loops call `updateFullScreenUiPresentation()`, and Arcomage's calls `updateWholeScaleUiPresentation()`. The
 * renderer starts every frame with the vanilla layout.
 */
void updateUiPresentation();

/**
 * Sets the layout of a screen that fills the window and has no widget tree, like the loading screen and the movies:
 * the whole window when the resizable interface is switched on, 640x480 units centered in the window when not. Has to
 * be called before `BeginScene2D()`.
 */
void updateFullScreenUiPresentation();

/**
 * Sets the layout of a 640x480 screen whose art is only scaled by whole steps, like Arcomage's board: centered at a
 * whole scale when the resizable interface is switched on, like `updateFullScreenUiPresentation()` when not. Has to be
 * called before `BeginScene2D()`.
 */
void updateWholeScaleUiPresentation();

/**
 * Lays the active tree out again in the layout of the frame on screen, for the widgets its windows changed while that
 * frame was drawn. The hover text then reads what the frame shows.
 */
void relayoutPresentedGui();
