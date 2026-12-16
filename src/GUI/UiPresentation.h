#pragma once

/**
 * Picks the layout of the frame about to be drawn, and has to be called before `BeginScene2D()`. The tree of the
 * topmost window that has one is drawn. When every window has a tree, it's laid out over the whole window if the
 * resizable interface is switched on, and at 640x480 units centered in the window if not. When a window has none,
 * above the tree or under it, the tree is laid out at 640x480 units, which is the vanilla layout that window draws in.
 * With no window open, the frame gets the layout of `updateFullScreenUiPresentation()`.
 *
 * The loops that draw the ported screens call this: the loop of the game's states, the game's, the Esc menu's and the
 * box progress bar's over the game screen. The loading screen's and the movies' loops call
 * `updateFullScreenUiPresentation()`. Every other loop draws vanilla screens, and the renderer starts every frame with
 * the vanilla layout for them.
 */
void updateUiPresentation();

/**
 * Sets the layout of a screen that fills the window and has no widget tree, like the loading screen and the movies:
 * the whole window when the resizable interface is switched on, 640x480 units centered in the window when not. Has to
 * be called before `BeginScene2D()`.
 */
void updateFullScreenUiPresentation();

/**
 * Lays the active tree out again for the widgets changed since the frame on screen was drawn, in that frame's layout.
 * Input that comes between frames then reaches a window opened since.
 */
void relayoutPresentedGui();
