#include "SignalEndpoint.h"

#include "Signal.h"

SignalEndpoint::~SignalEndpoint() {
    while (!_incoming.empty())
        _incoming.back()->disconnect(this);
}
