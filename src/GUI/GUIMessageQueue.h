#pragma once

#include <optional>

#include "GUI/GUIEnums.h"

#include "Library/Signals/SignalEndpoint.h"

struct GUIMessage {
    UIMessageType type = UIMSG_0;
    int param = 0;
    int param2 = 0;
};

/**
 * Messages of the interface, kept in the deferred calls, see `DeferredCalls`, so that messages and calls run in the order
 * they were posted.
 */
class GUIMessageQueue : public SignalEndpoint {
 public:
    /**
     * Drops the messages and the deferred calls of the current frame.
     */
    void clear();

    /**
     * Drops the messages and the deferred calls of the current and the next frame.
     */
    void clearAll();

    void swapFrames();

    void addMessageCurrentFrame(UIMessageType msg, int param = 0, int param2 = 0);

    void addMessageNextFrame(UIMessageType msg, int param = 0, int param2 = 0);

    /**
     * Runs the deferred calls in order up to the oldest message of the current frame, and takes it. A loop that handles
     * messages calls this until it returns false.
     *
     * @param msg                       Type of the message.
     * @param param                     First parameter, or null.
     * @param param2                    Second parameter, or null.
     * @return                          Whether there was a message, the arguments are left as they are otherwise.
     */
    [[nodiscard]] bool popMessage(UIMessageType *msg, int *param, int *param2);

 private:
    std::optional<GUIMessage> _taken;
};
