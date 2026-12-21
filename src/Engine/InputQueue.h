#pragma once

#include <functional>

#include "Library/Signals/DeferredCalls.h"

/**
 * Posts a command, a call of game code that no window or widget owns, to run where the frame runs its deferred calls,
 * see `DeferredCalls`. A command outlives whoever posted it, so it captures values, not pointers to what can die before
 * it runs.
 *
 * @param command                       Function to call.
 * @param flags                         When the command runs and whether it's input. The commands of keys and of the
 *                                      game's own actions are input, which `clearInput()` drops.
 */
void postCommand(std::function<void()> command, DeferredCallFlags flags);

/**
 * Drops the input of the current frame that hasn't run: commands and clicks.
 */
void clearInput();

/**
 * Drops the input of the current and the next frame.
 */
void clearAllInput();

/**
 * Runs the calls of the current frame in the order they were posted, and the calls they post for it.
 *
 * @param stop                          Checked before each call. Once it returns true, the calls left wait for the
 *                                      next run. Empty to run them all.
 */
void runDeferredCalls(const std::function<bool()> &stop = {});
