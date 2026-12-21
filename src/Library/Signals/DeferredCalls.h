#pragma once

#include <deque>
#include <functional>

class Object;

/**
 * Calls that objects defer to a point of the frame. The frame runs them where it handles the interface's messages,
 * so that a handler runs where the message it replaces would have.
 *
 * TODO(captainurist): handlers could run right at the input event once the traces are retraced for it.
 */
class DeferredCalls {
 public:
    /**
     * @param owner                     Object the call belongs to, it's dropped if the owner is destroyed first.
     * @param call                      Function to call.
     */
    void post(Object *owner, std::function<void()> call);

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
     * Drops the calls that haven't run, the way a click drops the interface's queued messages.
     */
    void clear();

    /**
     * @param owner                     Object whose calls to drop.
     */
    void drop(Object *owner);

 private:
    struct Call {
        Object *owner = nullptr;
        std::function<void()> call;
    };

    std::deque<Call> _calls;
};

/**
 * @return                              The deferred calls of the process.
 */
[[nodiscard]] DeferredCalls &deferredCalls();
