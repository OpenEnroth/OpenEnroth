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
 *                                      game's own actions are input, which `DeferredCalls::clearInput()` drops.
 */
void postCommand(std::function<void()> command, DeferredCallFlags flags);
