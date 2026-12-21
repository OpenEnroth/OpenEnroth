#pragma once

#include <deque>
#include <functional>

class SignalEndpoint;

/**
 * Calls that endpoints defer to a point of the frame. The frame runs them where it handles the interface's messages.
 *
 * TODO(captainurist): handlers could run right at the input event once the traces are retraced for it.
 */
class DeferredCalls {
 public:
    /**
     * @param owner                     Endpoint the call belongs to, it's dropped if the owner is destroyed first.
     * @param call                      Function to call.
     */
    void post(SignalEndpoint *owner, std::function<void()> call);

    /**
     * Runs the oldest call.
     *
     * @return                          Whether there was a call to run.
     */
    bool runOne();

    [[nodiscard]] bool empty() const {
        return _calls.empty();
    }

    /**
     * Drops the calls that haven't run.
     */
    void clear();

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
};

/**
 * @return                              The deferred calls of the process.
 */
[[nodiscard]] DeferredCalls &deferredCalls();
