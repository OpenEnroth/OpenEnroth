#include "DeferredCalls.h"

#include <algorithm>
#include <cassert>
#include <deque>
#include <functional>
#include <iterator>
#include <utility>

void DeferredCalls::post(SignalEndpoint *owner, std::function<void()> call, DeferredCallFlags flags) {
    assert(owner && call);
    std::deque<Call> &calls = (flags & DEFERRED_CALL_NEXT_FRAME) ? _nextFrameCalls : _calls;
    calls.push_back({owner, std::move(call), static_cast<bool>(flags & DEFERRED_CALL_INPUT)});
}

bool DeferredCalls::runOne() {
    if (_calls.empty())
        return false;
    std::function<void()> call = std::move(_calls.front().call);
    _calls.pop_front();
    call();
    return true;
}

void DeferredCalls::runAll(const std::function<bool()> &stop) {
    while ((!stop || !stop()) && runOne()) {}
}

void DeferredCalls::nextFrame() {
    std::ranges::move(_nextFrameCalls, std::back_inserter(_calls));
    _nextFrameCalls.clear();
}

void DeferredCalls::nextFrameHoldingInput() {
    auto input = std::ranges::stable_partition(_nextFrameCalls, std::not_fn(&Call::input));
    std::ranges::move(_nextFrameCalls.begin(), input.begin(), std::back_inserter(_calls));
    _nextFrameCalls.erase(_nextFrameCalls.begin(), input.begin());
}

void DeferredCalls::clearInput() {
    std::erase_if(_calls, [](const Call &call) { return call.input; });
}

void DeferredCalls::clearAllInput() {
    std::erase_if(_calls, [](const Call &call) { return call.input; });
    std::erase_if(_nextFrameCalls, [](const Call &call) { return call.input; });
}

void DeferredCalls::drop(SignalEndpoint *owner) {
    std::erase_if(_calls, [owner](const Call &call) { return call.owner == owner; });
    std::erase_if(_nextFrameCalls, [owner](const Call &call) { return call.owner == owner; });
}

DeferredCalls &deferredCalls() {
    static DeferredCalls result;
    return result;
}
