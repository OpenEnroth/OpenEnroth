#pragma once

#include <functional>

/**
 * Runs the Esc menu over the game until `leaveGameMenu()`, or until the game state changes, as the quick load key
 * changes it.
 */
void runGameMenu();

/**
 * Ends the Esc menu once the frame being processed is presented, as `QDialog::done()` ends the dialog's `exec()`. The
 * rest of the frame's input is dropped.
 *
 * @param action                        What the menu is left for, like going back to the game or loading another one.
 *                                      Called once the menu's loop has ended.
 */
void leaveGameMenu(std::function<void()> action);
