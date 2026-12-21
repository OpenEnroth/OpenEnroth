#include "FsmState.h"

#include <utility>

FsmAction FsmState::takeRequestedTransition() {
    if (_requestedTransition.empty())
        return FsmAction::none();
    return FsmAction::transition(std::exchange(_requestedTransition, {}));
}
