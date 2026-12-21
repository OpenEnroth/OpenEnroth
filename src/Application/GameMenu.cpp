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
#include "Engine/SaveLoad.h"
#include "Engine/Timer.h"
#include "Engine/EngineIocContainer.h"

#include "Library/Platform/Interface/PlatformEnums.h"
#include "Io/InputEnums.h"
#include "Io/KeyboardInputHandler.h"

#include "GUI/GUIMessageQueue.h"
#include "GUI/UI/UIGame.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/UI/UISaveLoad.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/UiPresentation.h"

#include "Media/Audio/AudioPlayer.h"
#include "Utility/MapAccess.h"

InputAction currently_selected_action_for_binding = INPUT_ACTION_INVALID;  // 506E68
std::unordered_set<InputAction> key_map_conflicted;  // 506E6C
std::unordered_map<InputAction, PlatformKey> curr_key_map;

Menu::Menu() {
    mouse = EngineIocContainer::ResolveMouse();
}

Menu::~Menu() = default;

void Menu::EventLoop() {
    UIMessageType msg;
    int param, param2;
    while (engine->_messageQueue->popMessage(&msg, &param, &param2)) {
        switch (msg) {
            case UIMSG_Escape:
                if (current_screen_type == SCREEN_MENU) {
                    gameTimer->setPaused(false);
                    current_screen_type = SCREEN_GAME;
                } else if (current_screen_type == SCREEN_SAVEGAME ||
                           current_screen_type == SCREEN_LOADGAME) {
                    current_screen_type = SCREEN_MENU;
                    pGUIWindow_CurrentMenu = std::make_unique<GUIWindow_GameMenu>();
                } else if (current_screen_type == SCREEN_OPTIONS) {
                    current_screen_type = SCREEN_MENU;
                    pGUIWindow_CurrentMenu = std::make_unique<GUIWindow_GameMenu>();
                } else if (current_screen_type == SCREEN_VIDEO_OPTIONS) {
                    current_screen_type = SCREEN_MENU;
                    pGUIWindow_CurrentMenu = std::make_unique<GUIWindow_GameMenu>();
                } else if (current_screen_type == SCREEN_KEYBOARD_OPTIONS) {
                    bool hasConflicts = !key_map_conflicted.empty();

                    if (hasConflicts) {
                        pAudioPlayer->playUISound(SOUND_error);
                        break; // deny to exit options until all key conflicts are solved
                    } else {
                        keyboardActionMapping->applyKeybindings(curr_key_map);
                    }

                    current_screen_type = SCREEN_MENU;
                    pGUIWindow_CurrentMenu = std::make_unique<GUIWindow_GameMenu>();
                }
                continue;
            case UIMSG_QuickLoad:
                quickLoadGame();
                break;
            default:
                break;
        }
    }
}

void Menu::MenuLoop() {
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

        EventLoop();
    }

    pGUIWindow_CurrentMenu = nullptr;

    gamma_preview_image.reset();
}
