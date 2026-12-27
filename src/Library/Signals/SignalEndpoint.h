#pragma once

#include <vector>

class SignalBase;

/**
 * Base of the classes that signals call. A connection ends when either end of it is destroyed. The receiver's end is
 * this class. The emitter's end is the `Signal` itself, which is a member of the emitting class and is destroyed with
 * it. So a class that only emits doesn't need this base.
 *
 * Rule for derived classes: neither the destructor nor those of the members may emit a signal that calls the object
 * itself. The connections only end in the destructor of this class, which runs last, so the slot would run on an object
 * that is partly gone.
 *
 * Endpoints are neither copied nor moved, because signals hold their address.
 */
class SignalEndpoint {
 public:
    SignalEndpoint() = default;
    virtual ~SignalEndpoint();

    SignalEndpoint(const SignalEndpoint &) = delete;
    SignalEndpoint &operator=(const SignalEndpoint &) = delete;

 private:
    friend class SignalBase;

    std::vector<SignalBase *> _incoming; // Signals with a connection into this endpoint, once for each connection.
};
