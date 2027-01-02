#include "LoadSlotState.h"

#include <memory>
#include <string>
#include <string_view>

#include "Engine/Engine.h"
#include "Engine/SaveLoad.h"

LoadSlotState::LoadSlotState() = default;
LoadSlotState::~LoadSlotState() = default;

FsmAction LoadSlotState::enter() {
    _uiLoadSaveSlot = std::make_unique<LoadGameScreen>(MENU_ALONE);
    _uiLoadSaveSlot->loadChosen().connect(this, [this](const std::string &fileName) {
        engine->_pendingLoadFileName = fileName;
        leave("slotConfirmed");
    });
    _uiLoadSaveSlot->closeRequested().connect(this, [this] { leave("back"); });
    return FsmAction::none();
}

FsmAction LoadSlotState::update() {
    return FsmAction::none();
}

void LoadSlotState::exit() {
    _uiLoadSaveSlot = nullptr;
}

void LoadSlotState::leave(std::string_view transition) {
    _uiLoadSaveSlot->page()->setEnabled(false); // So that another click or key in this frame can't choose something else.
    requestTransition(transition);
}
