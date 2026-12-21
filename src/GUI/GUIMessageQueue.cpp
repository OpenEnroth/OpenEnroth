#include "GUIMessageQueue.h"

#include "Library/Signals/DeferredCalls.h"

void GUIMessageQueue::clear() {
    deferredCalls().clear();
}

void GUIMessageQueue::clearAll() {
    deferredCalls().clearAll();
}

void GUIMessageQueue::swapFrames() {
    deferredCalls().nextFrame();
}

void GUIMessageQueue::addMessageCurrentFrame(UIMessageType msg, int param, int param2) {
    defer([this, message = GUIMessage{msg, param, param2}] { _taken = message; });
}

void GUIMessageQueue::addMessageNextFrame(UIMessageType msg, int param, int param2) {
    deferNextFrame([this, message = GUIMessage{msg, param, param2}] { _taken = message; });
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
