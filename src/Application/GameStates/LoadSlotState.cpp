#include "LoadSlotState.h"

#include <memory>

#include "Engine/Engine.h"
#include "Engine/SaveLoad.h"
#include "Engine/Timer.h"
#include "GUI/GUIMessageQueue.h"
#include "GUI/GUIWindow.h"
#include "GUI/UI/UISaveLoad.h"

LoadSlotState::LoadSlotState() = default;
LoadSlotState::~LoadSlotState() = default;

FsmAction LoadSlotState::enter() {
    current_screen_type = SCREEN_LOADGAME;
    bool isInGame = false;
    // Unfortunately there's a need to set this global pointer if we don't want to refactor the entire SaveLoad UI ( not worth it right now )
    pGUIWindow_CurrentMenu = std::make_unique<GUIWindow_Load>(isInGame);
    _uiLoadSaveSlot = static_cast<GUIWindow_Load*>(pGUIWindow_CurrentMenu.get());
    _uiLoadSaveSlot->saveLoadButton().clicked().connect(_uiLoadSaveSlot, [this] {
        if (!_uiLoadSaveSlot->hasSelectedSlot())
            return;
        engine->_pendingLoadFileName = _uiLoadSaveSlot->selectedSlot().fileName;
        SetCurrentMenuID(MENU_LoadingProcInMainMenu);
        _transition = "slotConfirmed";
    });
    return FsmAction::none();
}

FsmAction LoadSlotState::update() {
    UIMessageType message;
    int param1, param2;
    while (engine->_messageQueue->popMessage(&message, &param1, &param2)) {
        switch (message) {
        case UIMSG_Escape: {
            gameTimer->setPaused(false);
            SetCurrentMenuID(MENU_MAIN);
            current_screen_type = SCREEN_GAME;
            return FsmAction::transition("back");
        }
        case UIMSG_QuickLoad: {
            _uiLoadSaveSlot->quickLoad();
            break;
        }
        default:
            break;
        }
    }

    if (!_transition.empty())
        return FsmAction::transition(std::exchange(_transition, ""));
    return FsmAction::none();
}

void LoadSlotState::exit() {
    pGUIWindow_CurrentMenu = nullptr;
    _uiLoadSaveSlot = nullptr;
}
