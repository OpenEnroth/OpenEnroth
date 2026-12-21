#include "DeferredCalls.h"

#include <cassert>
#include <utility>

void DeferredCalls::post(SignalEndpoint *owner, std::function<void()> call) {
    assert(owner && call);
    _calls.push_back({owner, std::move(call)});
}

void DeferredCalls::postNextFrame(SignalEndpoint *owner, std::function<void()> call) {
    assert(owner && call);
    _nextFrameCalls.push_back({owner, std::move(call)});
}

bool DeferredCalls::runOne() {
    if (_calls.empty())
        return false;
    std::function<void()> call = std::move(_calls.front().call);
    _calls.pop_front();
    call();
    return true;
}

void DeferredCalls::nextFrame() {
    assert(_calls.empty());
    _calls.swap(_nextFrameCalls);
}

void DeferredCalls::clear() {
    _calls.clear();
}

void DeferredCalls::clearAll() {
    _calls.clear();
    _nextFrameCalls.clear();
}

void DeferredCalls::drop(SignalEndpoint *owner) {
    std::erase_if(_calls, [owner](const Call &call) { return call.owner == owner; });
    std::erase_if(_nextFrameCalls, [owner](const Call &call) { return call.owner == owner; });
}

DeferredCalls &deferredCalls() {
    static DeferredCalls result;
    return result;
}
