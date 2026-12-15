#pragma once

/**
 * Picks the layout of the frame about to be drawn. The tree of the topmost window that has one is drawn. When every
 * window has a tree, it's laid out over the whole window if the resizable interface is switched on, and at 640x480
 * units centered in the window if not. When a window has none, above the tree or under it, the tree is laid out at
 * 640x480 units, which is the vanilla layout that window draws in.
 *
 * The loops that draw the ported screens call this before they draw: the main menu's, the game's, the Esc menu's and
 * the box progress bar's over the game screen. Every other loop draws vanilla screens, and the renderer starts every
 * frame with the vanilla layout for them.
 */
void updateUiPresentation();

/**
 * Sets the layout of a full-screen screen that has no window: the whole window when the resizable interface is
 * switched on, 640x480 units centered in the window when not.
 */
void updateFullScreenUiPresentation();
