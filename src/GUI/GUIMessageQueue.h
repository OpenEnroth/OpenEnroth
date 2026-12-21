#pragma once

#include <functional>
#include <optional>

#include "GUI/GUIEnums.h"

#include "Library/Signals/SignalEndpoint.h"

struct GUIMessage {
    UIMessageType type = UIMSG_0;
    int param = 0;
    int param2 = 0;
};

/**
 * Messages of the interface, kept as input in the deferred calls, see `DeferredCalls`, so that messages and calls run
 * in the order they were posted.
 */
class GUIMessageQueue : public SignalEndpoint {
 public:
    /**
     * Drops the input of the current frame: messages, commands and clicks.
     */
    void clear();

    /**
     * Drops the input of the current and the next frame.
     */
    void clearAll();

    void swapFrames();

    void addMessageCurrentFrame(UIMessageType msg, int param = 0, int param2 = 0);

    void addMessageNextFrame(UIMessageType msg, int param = 0, int param2 = 0);

    /**
     * Queues a command, input that game code posts in place of a message. A command outlives whoever posted it, so it
     * captures values, not pointers to what can die before it runs.
     *
     * @param command                   Function to call where the current frame handles its messages.
     */
    void addCommandCurrentFrame(std::function<void()> command);

    /**
     * @param command                   Function to call where the next frame handles its messages.
     */
    void addCommandNextFrame(std::function<void()> command);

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

    /**
     * Runs the oldest deferred call of the current frame, for a loop that takes no messages. A message that comes up is
     * dropped.
     *
     * @return                          Whether there was a call to run.
     */
    bool runOne();

 private:
    std::optional<GUIMessage> _taken;
};
