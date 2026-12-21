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

void GUIMessageQueue::addMessageCurrentFrame(UIMessageType msg, int param, int param2) {
    addCommandCurrentFrame([this, message = GUIMessage{msg, param, param2}] { _taken = message; });
}

void GUIMessageQueue::addMessageNextFrame(UIMessageType msg, int param, int param2) {
    addCommandNextFrame([this, message = GUIMessage{msg, param, param2}] { _taken = message; });
}

void GUIMessageQueue::addCommandCurrentFrame(std::function<void()> command) {
    defer(std::move(command), DEFERRED_CALL_INPUT);
}

void GUIMessageQueue::addCommandNextFrame(std::function<void()> command) {
    defer(std::move(command), DEFERRED_CALL_INPUT | DEFERRED_CALL_NEXT_FRAME);
}

bool GUIMessageQueue::popMessage(UIMessageType *msg, int *param, int *param2) {
    while (deferredCalls().runOne()) {
        if (!_taken)
            continue;
        *msg = _taken->type;
        if (param)
            *param = _taken->param;
        if (param2)
            *param2 = _taken->param2;
        _taken.reset();
        return true;
    }
    return false;
}

bool GUIMessageQueue::runOne() {
    if (!deferredCalls().runOne())
        return false;
    _taken.reset();
    return true;
}
