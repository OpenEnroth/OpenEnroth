#pragma once

class Gui;

/**
 * Picks the layout of the frame about to be drawn, and has to be called before `BeginScene2D()`. The tree of the
 * active window is drawn, see `activeWindow()`, laid out over the whole window if the resizable interface is switched
 * on, and at 640x480 units centered in the window if not. Popups have no tree and draw in the layout of the screen
 * under them. With no tree to draw, the frame gets the layout of `updateFullScreenUiPresentation()`.
 *
 * The loops that draw the ported screens call this: the loop of the game's states, the game's, the Esc menu's, party
 * creation's, the final certificate's and the box progress bar's over the game screen. The loading screen's and the
 * movies' loops call `updateFullScreenUiPresentation()`, and Arcomage's frames call `updateWholeScaleUiPresentation()`.
 * The renderer starts every frame with the vanilla layout.
 */
void updateUiPresentation();

/**
 * Sets the layout of a screen that fills the window and has no widget tree, like the loading screen and the movies:
 * the whole window when the resizable interface is switched on, 640x480 units centered in the window when not. Has to
 * be called before `BeginScene2D()`.
 */
void updateFullScreenUiPresentation();

/**
 * Picks the layout of a frame of a screen whose art is only scaled by whole steps, like Arcomage's board, makes the
 * screen's tree the active one and lays it out in that layout over the whole window: at a whole scale when the
 * resizable interface is switched on, and on the pixels of the vanilla layout when not, see
 * `extendedLegacyUiTransform()`. Has to be called before `BeginScene2D()`.
 *
 * @param gui                           Tree of the screen, the one drawn in the frame.
 */
void updateWholeScaleUiPresentation(Gui *gui);

/**
 * Lays the active tree out again in the layout of the frame on screen, for the widgets its windows changed while that
 * frame was drawn. The hover text then reads what the frame shows.
 */
void relayoutPresentedGui();
