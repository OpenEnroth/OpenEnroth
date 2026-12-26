#pragma once

#include "GUI/GUIEnums.h"

#include "ScreenDeleter.h"

class BranchlessDialogueScreen;
class ChestScreen;
class GameOverScreen;
class HouseScreen;
class MovieScreen;
class Screen;
class SpellTargetScreen;

extern ScreenPtr<Screen> pPrimaryWindow;
extern ScreenPtr<Screen> pGUIWindow_CurrentMenu;
extern ScreenPtr<ChestScreen> pGUIWindow_CurrentChest;
extern ScreenPtr<HouseScreen> window_SpeakInHouse;
extern ScreenPtr<Screen> pDialogueWindow;
extern ScreenPtr<SpellTargetScreen> pGUIWindow_CastTargetedSpell;
extern ScreenPtr<GameOverScreen> pGameOverWindow;
extern ScreenPtr<BranchlessDialogueScreen> pGUIWindow_BranchlessDialogue;
extern ScreenPtr<MovieScreen> pMovieWindow; // Movie over the running game, see `playMovie()`.

/**
 * @return                              The topmost screen whose page takes input, see `Gui::isLive()`, or null.
 */
[[nodiscard]] Screen *activeScreen();

/**
 * @return                              The screen that fills the interface now, see `Screen::showAsRootPage()`, or
 *                                      null.
 */
[[nodiscard]] Screen *baseScreen();

/**
 * @return                              Type of the topmost screen that shows and has one, see
 *                                      `Screen::screenType()`, or `SCREEN_VIDEO` when there is none, like at
 *                                      startup.
 */
[[nodiscard]] ScreenType currentScreenType();

/**
 * Calls `escape()` of the active screen, see `activeScreen()`, for game code that closes whatever is on top.
 */
void escapeTopScreen();

/**
 * Closes every screen over the game screen and goes back to it. Also closes the popup and unloads the movie.
 */
void closeAllScreens();

/**
 * Closes the targeted spell screen and returns to the game screen, except over the character screen, where it only
 * resets the cursor.
 */
void closeTargetedSpellWindow();

/**
 * Closes the house, the menu and the chest and returns to the game screen unpaused. Closes the targeted spell screen
 * too, except over the character screen, where it only resets the cursor. Makes the next character who can act the
 * active one, if the active one can't act or is recovering.
 */
void onEscape();

/**
 * Closes the conversation and lets the game go on. A follower who leaves after it goes now, see
 * `npcIdToDismissAfterDialogue`.
 */
void DialogueEnding();
