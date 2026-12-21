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

void SignalEndpoint::defer(std::function<void()> call) {
    deferredCalls().post(this, std::move(call));
}

void SignalEndpoint::deferNextFrame(std::function<void()> call) {
    deferredCalls().postNextFrame(this, std::move(call));
}
