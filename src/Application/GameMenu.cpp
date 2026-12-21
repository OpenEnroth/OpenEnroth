#include <memory>
#include <unordered_set>
#include <unordered_map>
#include <string>

#include "GameMenu.h"

#include "Game.h"

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/Timer.h"
#include "Engine/EngineIocContainer.h"

#include "Library/Platform/Interface/PlatformEnums.h"
#include "Io/InputEnums.h"

#include "GUI/GUIMessageQueue.h"
#include "GUI/UI/UIGame.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/UI/UISaveLoad.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/UiPresentation.h"

#include "Utility/MapAccess.h"

InputAction currently_selected_action_for_binding = INPUT_ACTION_INVALID;  // 506E68
std::unordered_set<InputAction> key_map_conflicted;  // 506E6C
std::unordered_map<InputAction, PlatformKey> curr_key_map;

void runGameMenu() {
    std::shared_ptr<Io::Mouse> mouse = EngineIocContainer::ResolveMouse();

    gameTimer->setPaused(true);
    current_screen_type = SCREEN_MENU;

    pGUIWindow_CurrentMenu = std::make_unique<GUIWindow_GameMenu>();

    gamma_preview_image = GraphicsImage::Create(render->MakeViewportScreenshot(155, 117));

    pParty->resetCharacterEmotions();

    while (uGameState == GAME_STATE_PLAYING &&
           (current_screen_type == SCREEN_MENU ||
            current_screen_type == SCREEN_SAVEGAME ||
            current_screen_type == SCREEN_LOADGAME ||
            current_screen_type == SCREEN_OPTIONS ||
            current_screen_type == SCREEN_VIDEO_OPTIONS ||
            current_screen_type == SCREEN_KEYBOARD_OPTIONS)) {
        MessageLoopWithWait();

        GameUI_WritePointedObjectStatusString();
        updateUiPresentation();
        if (auto *screen = dynamic_cast<GameScreenGui *>(Gui::active()); screen && screen->showsWorldAroundView())
            engine->drawWorld();
        render->BeginScene2D();
        engine->DrawGUI();
        GUI_UpdateWindows();
        mouse->DrawCursor();
        render->Present();

        while (engine->_messageQueue->runOne()) {}
    }

    pGUIWindow_CurrentMenu = nullptr;

    gamma_preview_image.reset();
}
