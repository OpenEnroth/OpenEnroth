#pragma once

/**
 * Picks the layout of the frame about to be drawn. When the window on top has a widget tree, the tree is laid out over
 * the whole window if the resizable interface is switched on, and at 640x480 units centered in the window if not.
 * A window without a tree gets the vanilla 640x480 layout and the vanilla game viewport.
 *
 * The loops that draw the ported screens call this before they draw: the main menu's, the game's, the Esc menu's and
 * the box progress bar's over the game screen. Every other loop draws vanilla screens, and the renderer starts every
 * frame with the vanilla layout for them.
 */
void updateUiPresentation();
