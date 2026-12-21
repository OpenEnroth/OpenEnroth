#include "InputQueue.h"

#include <utility>

#include "Library/Signals/SignalEndpoint.h"

static SignalEndpoint &commandOwner() {
    (void) deferredCalls(); // Constructed first, so that it's destroyed after the owner, whose destructor drops its calls.
    static SignalEndpoint owner;
    return owner;
}

void postCommand(std::function<void()> command, DeferredCallFlags flags) {
    commandOwner().defer(std::move(command), flags);
}

void clearInput() {
    deferredCalls().clearInput();
}

void clearAllInput() {
    deferredCalls().clearAllInput();
}

void runDeferredCalls(const std::function<bool()> &stop) {
    while ((!stop || !stop()) && deferredCalls().runOne()) {}
}
