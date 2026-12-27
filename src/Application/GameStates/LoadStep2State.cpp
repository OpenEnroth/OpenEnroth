#include "LoadStep2State.h"

#include <memory>

#include "Engine/Engine.h"

#include "GUI/Screens/CopyrightScreen.h"

FsmAction LoadStep2State::enter() {
    _screen = std::make_unique<CopyrightScreen>();
    _isFirstPass = true;
    return FsmAction::none();
}

FsmAction LoadStep2State::update() {
    // Loading takes a while, so the copyright screen is painted once before it.
    if (_isFirstPass) {
        _isFirstPass = false;
    } else {
        engine->SecondaryInitialization();
        FinalInitialization();
        //In case we want to test a slower loading
        //std::this_thread::sleep_for(std::chrono::seconds(1));
        return FsmAction::transition("done");
    }
    return FsmAction::none();
}

void LoadStep2State::exit() {
    _screen.reset();
    _isFirstPass = false;
}
