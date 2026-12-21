#pragma once

#include <functional>
#include <vector>

#include "DeferredCalls.h"

class SignalBase;

/**
 * Base of what signals connect, the way `QObject` is in Qt. An endpoint disconnects every connection into it when it's
 * destroyed, and drops the calls it deferred that haven't run yet. Endpoints are neither copied nor moved, because
 * signals and the deferred calls hold their address.
 */
class SignalEndpoint {
 public:
    SignalEndpoint();
    virtual ~SignalEndpoint();

    SignalEndpoint(const SignalEndpoint &) = delete;
    SignalEndpoint &operator=(const SignalEndpoint &) = delete;

    /**
     * Queues a call to run where the frame runs deferred calls, see `DeferredCalls`. The call is dropped if this
     * endpoint is destroyed first.
     *
     * @param call                      Function to call.
     * @param flags                     When the call runs and whether it's input.
     */
    void defer(std::function<void()> call, DeferredCallFlags flags = {});

 private:
    friend class SignalBase;

    std::vector<SignalBase *> _incoming; // Signals with a connection into this endpoint, once for each connection.
};
