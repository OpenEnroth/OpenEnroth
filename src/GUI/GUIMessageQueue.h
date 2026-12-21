#pragma once

#include <functional>

#include "Library/Signals/SignalEndpoint.h"

/**
 * Input of the interface, the commands that game code posts and the clicks of widgets, kept in the deferred calls, see
 * `DeferredCalls`, so that it runs in the order it was posted.
 */
class GUIMessageQueue : public SignalEndpoint {
 public:
    /**
     * Drops the input of the current frame: commands and clicks.
     */
    void clear();

    /**
     * Drops the input of the current and the next frame.
     */
    void clearAll();

    void swapFrames();

    /**
     * Queues a command, input that game code posts. A command outlives whoever posted it, so it captures values, not
     * pointers to what can die before it runs.
     *
     * @param command                   Function to call where the current frame runs its input.
     */
    void addCommandCurrentFrame(std::function<void()> command);

    /**
     * @param command                   Function to call where the next frame runs its input.
     */
    void addCommandNextFrame(std::function<void()> command);

    /**
     * Runs the oldest deferred call of the current frame. A loop that runs the input calls this until it returns false.
     *
     * @return                          Whether there was a call to run.
     */
    bool runOne();
};
