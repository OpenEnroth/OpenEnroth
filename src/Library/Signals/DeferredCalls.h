#pragma once

#include <deque>
#include <functional>

#include "Utility/Flags.h"

class SignalEndpoint;

enum class DeferredCallFlag {
    DEFERRED_NEXT_FRAME = 0x1, // Runs in the next frame.
    DEFERRED_INPUT = 0x2, // A click or a command, which `clearInput()` drops. A signal's notification isn't input.
};
using enum DeferredCallFlag;
MM_DECLARE_FLAGS(DeferredCallFlags, DeferredCallFlag)
MM_DECLARE_OPERATORS_FOR_FLAGS(DeferredCallFlags)

/**
 * Calls that endpoints defer to a point of the frame, where the frame handles the interface's messages. Calls deferred
 * to the next frame wait until `nextFrame()`.
 *
 * TODO(captainurist): handlers could run right at the input event once the traces are retraced for it.
 */
class DeferredCalls {
 public:
    /**
     * @param owner                     Endpoint the call belongs to, it's dropped if the owner is destroyed first.
     * @param call                      Function to call.
     * @param flags                     When the call runs and whether it's input.
     */
    void post(SignalEndpoint *owner, std::function<void()> call, DeferredCallFlags flags = {});

    /**
     * Runs the oldest call of this frame.
     *
     * @return                          Whether there was a call to run.
     */
    bool runOne();

    /**
     * Makes the calls deferred to the next frame the calls of this frame. This frame's calls must have run.
     */
    void nextFrame();

    /**
     * @return                          Whether no call waits, in this frame or the next.
     */
    [[nodiscard]] bool empty() const {
        return _calls.empty() && _nextFrameCalls.empty();
    }

    /**
     * Drops the input of this frame that hasn't run, the way a click drops what's queued.
     */
    void clearInput();

    /**
     * Drops the input of this frame and the next that hasn't run.
     */
    void clearAllInput();

    /**
     * @param owner                     Endpoint whose calls to drop.
     */
    void drop(SignalEndpoint *owner);

 private:
    struct Call {
        SignalEndpoint *owner = nullptr;
        std::function<void()> call;
        bool input = false;
    };

    std::deque<Call> _calls;
    std::deque<Call> _nextFrameCalls;
};

/**
 * @return                              The deferred calls of the process.
 */
[[nodiscard]] DeferredCalls &deferredCalls();
