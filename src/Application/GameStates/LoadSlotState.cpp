#include "LoadSlotState.h"

#include <memory>
#include <string>
#include <string_view>

#include "Engine/Engine.h"
#include "Engine/SaveLoad.h"
#include "Engine/Timer.h"
#include "GUI/GUIWindow.h"
#include "GUI/UI/UISaveLoad.h"
#include "GUI/UiPresentation.h"
#include "GUI/Widgets/Gui.h"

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
        leave("slotConfirmed");
    });
    _uiLoadSaveSlot->quickLoadRequested().connect(this, [this] { _uiLoadSaveSlot->quickLoad(); });
    _uiLoadSaveSlot->closeRequested().connect(this, [this] {
        gameTimer->setPaused(false);
        SetCurrentMenuID(MENU_MAIN);
        current_screen_type = SCREEN_GAME;
        leave("back");
    });
    return FsmAction::none();
}

FsmAction LoadSlotState::update() {
    gui()->runTimers();

    return FsmAction::none();
}

void LoadSlotState::leave(std::string_view transition) {
    _uiLoadSaveSlot->page()->setEnabled(false); // Until the state changes.
    requestTransition(transition);
}

void LoadSlotState::exit() {
    pGUIWindow_CurrentMenu = nullptr;
    _uiLoadSaveSlot = nullptr;
}
