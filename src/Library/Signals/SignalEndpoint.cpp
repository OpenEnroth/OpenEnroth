#include "SignalEndpoint.h"

#include <utility>

#include "DeferredCalls.h"
#include "Signal.h"

SignalEndpoint::SignalEndpoint() = default;

SignalEndpoint::~SignalEndpoint() {
    while (!_incoming.empty())
        _incoming.back()->disconnect(this);
    deferredCalls().drop(this);
}

void SignalEndpoint::defer(std::function<void()> call, DeferredCallFlags flags) {
    deferredCalls().post(this, std::move(call), flags);
}

