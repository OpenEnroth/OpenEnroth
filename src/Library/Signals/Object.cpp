#include "Object.h"

#include <utility>

#include "DeferredCalls.h"
#include "Signal.h"

Object::Object() = default;

Object::~Object() {
    while (!_incoming.empty())
        _incoming.back()->disconnect(this);
    deferredCalls().drop(this);
}

void Object::defer(std::function<void()> call) {
    deferredCalls().post(this, std::move(call));
}
