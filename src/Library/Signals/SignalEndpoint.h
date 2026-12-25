#pragma once

#include <vector>

class SignalBase;

/**
 * Base of the classes that signals call. A class that only emits doesn't need it. An endpoint disconnects every
 * connection into it when it's destroyed. Endpoints are neither copied nor moved, because signals hold their address.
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
