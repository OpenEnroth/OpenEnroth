#pragma once

#include <queue>
#include <string>
#include <cassert>

#include "GUI/GUIEnums.h"

struct GUIMessage {
    UIMessageType type = UIMSG_0;
    int param = 0;
    int param2 = 0;
};

struct GUIFrameMessageQueue {
    GUIFrameMessageQueue() {}

    void clear();
    bool empty() { return messageQueue.empty(); }
    void popMessage(UIMessageType *msg, int *param, int *param2);
    void peekMessage(UIMessageType *msg, int *param, int *param2);
    void addGUIMessage(UIMessageType msg, int param, int param2);

    std::queue<GUIMessage> messageQueue;
};

class GUIMessageQueue {
 public:
    GUIMessageQueue() {}

    bool haveMessages() {
        return !_currentFrameQueue.empty();
    }

    /**
     * Drops the messages of the current frame and the deferred calls, see `DeferredCalls`.
     */
    void clear();

    /**
     * Drops the messages of the current and the next frame and the deferred calls.
     */
    void clearAll();

    void swapFrames() {
        _nextFrameQueue.messageQueue.swap(_currentFrameQueue.messageQueue);
        assert(_nextFrameQueue.empty());
    }

    void addMessageCurrentFrame(UIMessageType msg, int param = 0, int param2 = 0) {
        _currentFrameQueue.addGUIMessage(msg, param, param2);
    }

    void addMessageNextFrame(UIMessageType msg, int param = 0, int param2 = 0) {
        _nextFrameQueue.addGUIMessage(msg, param, param2);
    }

    /**
     * Runs the deferred calls, see `DeferredCalls`, then takes the oldest message of the current frame. A loop that
     * handles messages calls this until it returns false, so the calls run where the messages they replace would.
     *
     * @param msg                       Type of the message.
     * @param param                     First parameter, or null.
     * @param param2                    Second parameter, or null.
     * @return                          Whether there was a message, the arguments are left as they are otherwise.
     */
    bool popMessage(UIMessageType *msg, int *param, int *param2);

    void peekMessage(UIMessageType *msg, int *param, int *param2) {
        _currentFrameQueue.peekMessage(msg, param, param2);
    }

 private:
    GUIFrameMessageQueue _currentFrameQueue;
    GUIFrameMessageQueue _nextFrameQueue;
};
