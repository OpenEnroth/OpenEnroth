#pragma once

#include <deque>
#include <functional>

#include "Utility/Flags.h"

class SignalEndpoint;

enum class DeferredCallFlag {
    DEFERRED_CALL_NEXT_FRAME = 0x1,
    DEFERRED_CALL_INPUT = 0x2, // A request that hasn't acted yet, like a click, which `clearInput()` drops. A
                               // notification of a change already made isn't input.
};
using enum DeferredCallFlag;
MM_DECLARE_FLAGS(DeferredCallFlags, DeferredCallFlag)
MM_DECLARE_OPERATORS_FOR_FLAGS(DeferredCallFlags)

/**
 * Calls that endpoints defer to a point of the frame, where the frame runs the interface's input. Calls deferred to the
 * next frame wait until `nextFrame()`.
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
     * Runs the calls of this frame in the order they were posted, and the calls they post for it.
     *
     * @param stop                      Checked before each call. Once it returns true, the calls left wait for the
     *                                  next run. Empty to run them all.
     */
    void runAll(const std::function<bool()> &stop = {});

    /**
     * Makes the calls deferred to the next frame the calls of this frame, after the ones that `runAll()` left.
     */
    void nextFrame();

    /**
     * Same as `nextFrame()`, but the calls posted with `DEFERRED_CALL_INPUT` go on waiting for the next frame.
     */
    void nextFrameHoldingInput();

    /**
     * @return                          Whether no call waits, in this frame or the next.
     */
    [[nodiscard]] bool empty() const {
        return _calls.empty() && _nextFrameCalls.empty();
    }

    /**
     * Drops the calls of this frame posted with `DEFERRED_CALL_INPUT` that haven't run.
     */
    void clearInput();

    /**
     * Drops the calls of this frame and the next posted with `DEFERRED_CALL_INPUT` that haven't run.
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
