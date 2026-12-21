#pragma once

#include <deque>
#include <functional>

class SignalEndpoint;

/**
 * Calls that endpoints defer to a point of the frame, the one where the interface handles its input. Calls deferred to
 * the next frame wait until `nextFrame()`.
 *
 * TODO(captainurist): handlers could run right at the input event once the traces are retraced for it.
 */
class DeferredCalls {
 public:
    /**
     * @param owner                     Endpoint the call belongs to, it's dropped if the owner is destroyed first.
     * @param call                      Function to call in this frame.
     */
    void post(SignalEndpoint *owner, std::function<void()> call);

    /**
     * @param owner                     Endpoint the call belongs to, it's dropped if the owner is destroyed first.
     * @param call                      Function to call in the next frame.
     */
    void postNextFrame(SignalEndpoint *owner, std::function<void()> call);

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
     * Drops the calls of this frame that haven't run.
     */
    void clear();

    /**
     * Drops the calls of this frame and the next.
     */
    void clearAll();

    /**
     * @param owner                     Endpoint whose calls to drop.
     */
    void drop(SignalEndpoint *owner);

 private:
    struct Call {
        SignalEndpoint *owner = nullptr;
        std::function<void()> call;
    };

    std::deque<Call> _calls;
    std::deque<Call> _nextFrameCalls;
};

/**
 * @return                              The deferred calls of the process.
 */
[[nodiscard]] DeferredCalls &deferredCalls();
