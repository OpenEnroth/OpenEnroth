#include "LoadSlotState.h"

#include <memory>
#include <string>
#include <string_view>

#include "Engine/Engine.h"
#include "Engine/SaveLoad.h"
#include "GUI/Screens/LoadGameScreen.h"
#include "GUI/Screens/OpenScreens.h"

LoadSlotState::LoadSlotState() = default;
LoadSlotState::~LoadSlotState() = default;

FsmAction LoadSlotState::enter() {
    bool isInGame = false;
    // Unfortunately there's a need to set this global pointer if we don't want to refactor the entire SaveLoad UI ( not worth it right now )
    pGUIWindow_CurrentMenu = std::make_unique<LoadGameScreen>(isInGame);
    _uiLoadSaveSlot = static_cast<LoadGameScreen*>(pGUIWindow_CurrentMenu.get());
    _uiLoadSaveSlot->loadChosen().connect(this, [this](const std::string &fileName) {
        engine->_pendingLoadFileName = fileName;
        leave("slotConfirmed");
    });
    _uiLoadSaveSlot->quickLoadRequested().connect(this, [this] { _uiLoadSaveSlot->quickLoad(); });
    _uiLoadSaveSlot->closeRequested().connect(this, [this] { leave("back"); });
    return FsmAction::none();
}

FsmAction LoadSlotState::update() {
    return FsmAction::none();
}

void LoadSlotState::leave(std::string_view transition) {
    _uiLoadSaveSlot->page()->setEnabled(false); // So that another click or key in this frame can't choose something else.
    requestTransition(transition);
}

void LoadSlotState::exit() {
    pGUIWindow_CurrentMenu = nullptr;
    _uiLoadSaveSlot = nullptr;
}
