#pragma once

#include <string>
#include <string_view>

#include "Library/Signals/SignalEndpoint.h"

#include "FsmEventHandler.h"
#include "FsmAction.h"

/**
 * @brief Implement this abstract class to create a new State that can be added to an Fsm.
 * FsmState derives from FsmEventHandler, enabling reaction to platform application events (such as input, window events, etc.) 
 * by overriding the appropriate functions.
 */
class FsmState: public FsmEventHandler, public SignalEndpoint {
 public:
    virtual ~FsmState() = default;

    /*
    * @brief Called during each Fsm::update() iteration if this state is the current state in the Fsm.
    */
    virtual FsmAction update() = 0;

    /**
     * @brief Invoked within Fsm::update() when transitioning to this state as the new current state.
     */
    virtual FsmAction enter() = 0;

    /**
     * @brief Invoked within Fsm::update() when this state is replaced by a new current state.
     */
    virtual void exit() = 0;

    /**
     * Asks for a transition after this state's `update()`, for code that can't return one, like a slot. A transition
     * that `update()` returns wins.
     *
     * @param transitionName            Transition to take.
     */
    void requestTransition(std::string_view transitionName) {
        _requestedTransition = transitionName;
    }

    /**
     * @return                          Whether a transition was asked for with `requestTransition()` and not taken
     *                                  yet. A state stops running its input once it has asked for one, and leaves
     *                                  the rest of the frame's input to the next state.
     */
    [[nodiscard]] bool hasRequestedTransition() const {
        return !_requestedTransition.empty();
    }

    /**
     * @return                          The transition asked for with `requestTransition()`, or none. Clears the
     *                                  request.
     */
    [[nodiscard]] FsmAction takeRequestedTransition();

 private:
    std::string _requestedTransition;
};
