#pragma once

/**
 * Picks the layout of the frame about to be drawn. The resizable interface is used when it's switched on and the
 * window on top has a widget tree, and the vanilla 640x480 layout otherwise. For the resizable interface this sets the
 * renderer's transform and lays the tree out, for the vanilla layout it puts the vanilla game viewport back.
 *
 * The loops that draw the ported screens call this before they draw: the main menu's, the game's, the Esc menu's and
 * the box progress bar's over the game screen. Every other loop draws vanilla screens, and the renderer starts every
 * frame with the vanilla layout for them.
 */
void updateUiPresentation();
