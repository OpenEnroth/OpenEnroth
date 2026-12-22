#include "LoadSlotState.h"

#include <memory>
#include <string>

#include "Engine/Engine.h"
#include "Engine/SaveLoad.h"
#include "Engine/Timer.h"
#include "GUI/GUIWindow.h"
#include "GUI/UI/UISaveLoad.h"

#include "Io/KeyboardActionMapping.h"

#include "Library/Platform/Interface/PlatformEvents.h"
#include "Library/Signals/DeferredCalls.h"

LoadSlotState::LoadSlotState() = default;
LoadSlotState::~LoadSlotState() = default;

FsmAction LoadSlotState::enter() {
    current_screen_type = SCREEN_LOADGAME;
    bool isInGame = false;
    // Unfortunately there's a need to set this global pointer if we don't want to refactor the entire SaveLoad UI ( not worth it right now )
    pGUIWindow_CurrentMenu = std::make_unique<GUIWindow_Load>(isInGame);
    _uiLoadSaveSlot = static_cast<GUIWindow_Load*>(pGUIWindow_CurrentMenu.get());
    _uiLoadSaveSlot->loadChosen().connect(this, [this](const std::string &fileName) {
        engine->_pendingLoadFileName = fileName;
        SetCurrentMenuID(MENU_LoadingProcInMainMenu);
        requestTransition("slotConfirmed");
    });
    _uiLoadSaveSlot->closeRequested().connect(this, [this] {
        gameTimer->setPaused(false);
        SetCurrentMenuID(MENU_MAIN);
        current_screen_type = SCREEN_GAME;
        requestTransition("back");
    });
    return FsmAction::none();
}

FsmAction LoadSlotState::update() {
    deferredCalls().runAll([this] { return hasRequestedTransition(); });

    return FsmAction::none();
}

void LoadSlotState::exit() {
    pGUIWindow_CurrentMenu = nullptr;
    _uiLoadSaveSlot = nullptr;
}

bool LoadSlotState::keyPressEvent(const PlatformKeyEvent *event) {
    if (!event->isAutoRepeat && keyboardActionMapping->isBound(INPUT_ACTION_QUICK_LOAD, event->key)) {
        GUIWindow_Load *load = _uiLoadSaveSlot;
        load->defer([load] { load->quickLoad(); }, DEFERRED_CALL_INPUT);
    }
    return false;
}
