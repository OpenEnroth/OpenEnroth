#include "FsmState.h"

#include <string>

FsmAction FsmState::takeRequestedTransition() {
    if (_requestedTransition.empty())
        return FsmAction::none();
    std::string transition = _requestedTransition;
    _requestedTransition.clear();
    return FsmAction::transition(transition);
}
