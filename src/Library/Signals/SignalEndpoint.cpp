#include "SignalEndpoint.h"

#include "Signal.h"

SignalEndpoint::SignalEndpoint() = default;

SignalEndpoint::~SignalEndpoint() {
    while (!_incoming.empty())
        _incoming.back()->disconnect(this);
}

