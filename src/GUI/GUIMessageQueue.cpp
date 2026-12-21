#include "GUIMessageQueue.h"

#include <utility>

#include "Library/Signals/DeferredCalls.h"

void GUIMessageQueue::clear() {
    deferredCalls().clearInput();
}

void GUIMessageQueue::clearAll() {
    deferredCalls().clearAllInput();
}

void GUIMessageQueue::swapFrames() {
    deferredCalls().nextFrame();
}

void GUIMessageQueue::addCommandCurrentFrame(std::function<void()> command) {
    defer(std::move(command), DEFERRED_CALL_INPUT);
}

void GUIMessageQueue::addCommandNextFrame(std::function<void()> command) {
    defer(std::move(command), DEFERRED_CALL_INPUT | DEFERRED_CALL_NEXT_FRAME);
}

bool GUIMessageQueue::runOne() {
    return deferredCalls().runOne();
}
