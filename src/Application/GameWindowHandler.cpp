#include "GameWindowHandler.h"

#include <algorithm>
#include <vector>
#include <tuple>
#include <string>

#include "Arcomage/Arcomage.h"

#include "GUI/UI/UIPopup.h"

#include "Engine/Engine.h"
#include "Engine/InputQueue.h"
#include "Engine/Resources/EngineFileSystem.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Components/Control/EngineControlComponent.h"
#include "Engine/Components/Control/EngineController.h"
#include "Engine/Graphics/Camera.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Vis.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/EngineIocContainer.h"
#include "Engine/Timer.h"
#include "Engine/SaveLoad.h"
#include "Engine/Localization.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/UISaveLoad.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/Widget.h"

#include "Io/InputEnums.h"
#include "Io/KeyboardInputHandler.h"
#include "Io/Mouse.h"

#include "Media/Audio/AudioPlayer.h"
#include "Media/MediaPlayer.h"

#include "Library/Fsm/Fsm.h"
#include "Library/Image/Png.h"
#include "Library/Logger/Logger.h"
#include "Library/Platform/Application/PlatformApplication.h"
#include "Library/Platform/Interface/PlatformGamepad.h"

#include "Utility/Streams/FileOutputStream.h"

static char PlatformKeyToChar(PlatformKey key, PlatformModifiers mods) {
    if (key >= PlatformKey::KEY_DIGIT_0 && key <= PlatformKey::KEY_DIGIT_9) {
        return std::to_underlying(key) - std::to_underlying(PlatformKey::KEY_DIGIT_0) + '0';
    } else if (key >= PlatformKey::KEY_NUMPAD_0 && key <= PlatformKey::KEY_NUMPAD_9 && (mods & MOD_NUM)) {
        return std::to_underlying(key) - std::to_underlying(PlatformKey::KEY_NUMPAD_0) + '0';
    } else if (key >= PlatformKey::KEY_A && key <= PlatformKey::KEY_Z) {
        if (mods & MOD_SHIFT) {
            return std::to_underlying(key) - std::to_underlying(PlatformKey::KEY_A) + 'A';
        } else {
            return std::to_underlying(key) - std::to_underlying(PlatformKey::KEY_A) + 'a';
        }
    }

    return 0;
}


GameWindowHandler::GameWindowHandler() : PlatformEventFilter(EVENTS_ALL) {
    this->mouse = EngineIocContainer::ResolveMouse();
}

GameWindowHandler::~GameWindowHandler() {}

std::tuple<int, Pointi, Sizei> GameWindowHandler::GetWindowConfigPosition(const GameConfig *config) {
    std::vector<Recti> displays = platform->displayGeometries();

    Pointi pos = {config->window.PositionX.value(), config->window.PositionY.value()};
    Sizei size = {config->window.Width.value(), config->window.Height.value()};
    PlatformWindowMode mode = config->window.Mode.value();

    Recti displayRect;
    int display = config->window.Display.value();
    if (display > 0 && display < displays.size()) {
        displayRect = displays[display];
    } else if (!displays.empty()) {
        displayRect = displays[0];
    }

    if (mode == WINDOW_MODE_FULLSCREEN_BORDERLESS) {
        pos = displayRect.topLeft();
    } else if (Recti(Pointi(), displayRect.size()).contains(pos)) {
        pos += displayRect.topLeft();
    } else if (displayRect != Recti()) {
        pos = displayRect.center() - Pointi(size.w, size.h) / 2;
    } else {
        pos = Pointi(0, 0); // DisplayGeometries() failed so we just give up.
    }

    return std::make_tuple(display, pos, size);
}

std::tuple<int, Pointi, Sizei> GameWindowHandler::GetWindowRelativePosition(Pointi *position) {
    std::vector<Recti> displays = platform->displayGeometries();

    Sizei size = window->size();
    Pointi pos;
    if (position != nullptr) {
        pos = *position;
    } else {
        pos = window->position();
    }

    // Fallback is centered on display 0.
    Pointi relativePos = Pointi(-1, -1);
    int display = 0;

    for (size_t i = 0; i < displays.size(); i++) {
        if (displays[i].contains(pos)) {
            display = i;
            relativePos = pos - displays[i].topLeft();
            break;
        }
    }

    return std::make_tuple(display, relativePos, size);
}

void GameWindowHandler::UpdateWindowFromConfig(const GameConfig *config) {
    assert(config);

    Sizei size = {config->window.Width.value(), config->window.Height.value()};
    Pointi pos = std::get<1>(GetWindowConfigPosition(config));
    PlatformWindowMode mode = config->window.Mode.value();

    window->setPosition(pos);
    window->resize(size);
    window->setTitle(config->window.Title.value());
    window->setGrabsMouse(config->window.MouseGrab.value());
    window->setWindowMode(mode);
    window->setResizable(config->window.Resizable.value());
    window->setVisible(true);
}

void GameWindowHandler::UpdateConfigFromWindow(GameConfig *config) {
    assert(config);

    auto [display, relativePos, wsize] = GetWindowRelativePosition();

    // Skip updating window position in fullscreen where window always forcefully moved to {0,0} position.
    PlatformWindowMode mode = window->windowMode();
    if (mode == WINDOW_MODE_WINDOWED || mode == WINDOW_MODE_BORDERLESS) {
        config->window.PositionX.setValue(relativePos.x);
        config->window.PositionY.setValue(relativePos.y);
        config->window.Display.setValue(display);
    }
    // Skip updating window dimensions in borderless fullscreen as window always resized to monitor's resolution.
    if (mode != WINDOW_MODE_FULLSCREEN_BORDERLESS) {
        config->window.Width.setValue(wsize.w);
        config->window.Height.setValue(wsize.h);
    }
    config->window.Mode.setValue(mode);
    config->window.MouseGrab.setValue(window->grabsMouse());
    config->window.Resizable.setValue(window->isResizable());
}

void GameWindowHandler::OnScreenshot() {
    if (render) {
        engine->config->settings.ScreenshotNumber.increment();
        std::string path = fmt::format("screenshots/screenshot_{:05}.png", engine->config->settings.ScreenshotNumber.value());

        ufs->write(path, png::encode(render->MakeFullScreenshot()));
    }
}

bool GameWindowHandler::OnChar(PlatformKey key, int c) {
    bool textInputHandled = false;

    if (!keyboardInputHandler)
        return false;

    // backspace, enter, esc (text input), controls binding
    textInputHandled |= keyboardInputHandler->ProcessTextInput(key, c);

    // regular text input
    if (c != -1)
        textInputHandled |= keyboardInputHandler->ProcessTextInput(PlatformKey::KEY_CHAR, c);

    if (!textInputHandled)
        return GUI_HandleHotkey(key);  // try other hotkeys
    return false;
}

void GameWindowHandler::OnMouseLeftClick(Pointi position, bool isDoubleClick) {
    if (pArcomageGame->_gameInProgress) {
        pArcomageGame->_gui->mousePress({.button = BUTTON_LEFT, .position = position, .isDoubleClick = isDoubleClick});
    } else {
        pMediaPlayer->StopMovie();

        position = mouse->setPosition(position);

        if (GetCurrentMenuID() == MENU_CREATEPARTY)
            UI_OnKeyDown(PlatformKey::KEY_SELECT);

        if (engine) {
            engine->PickMouse(engine->config->gameplay.MouseInteractionDepth.value(), position.x, position.y,
                              &vis_decoration_noevent_filter, &vis_door_filter);
        }

        mouse->UI_OnMouseLeftClick(isDoubleClick);
    }
}

void GameWindowHandler::OnMouseRightClick(Pointi position) {
    if (pArcomageGame->_gameInProgress) {
        pArcomageGame->_gui->mousePress({.button = BUTTON_RIGHT, .position = position});
        return;
    }

    pMediaPlayer->StopMovie();
    position = mouse->setPosition(position);

    if (engine)
        engine->PickMouse(pCamera3D->GetMouseInfoDepth(), position.x, position.y, &vis_anything_filter, &vis_door_filter);

    // Decide here whether the right-press should enter "show popup" mode.
    if (current_screen_type == SCREEN_VIDEO || GetCurrentMenuID() == MENU_MAIN)
        return; // No popup mode on these screens.

    Sizei size = render->presentedUiTransform().size;
    if (position.x < 1 || position.y < 1 || position.x > size.w - 2 || position.y > size.h - 2) {
        back_to_game(); // Explicit cancel via edge of screen.
        return;
    }

    // TODO(captainurist): `UI_OnMouseRightClick` is a mixed-concern dispatcher — it both draws popups and runs actions
    // (potion mixing, identify/repair, monster-id speech). It should be split into two functions: one for popup
    // rendering (called from `GUI_UpdateWindows`) and one for press-time actions (called from here). When that split
    // happens, this `tryUseItemOnPortrait` call should be folded into the actions function so all "right-click
    // mutates something" paths sit alongside each other in the press handler.
    if (tryUseItemOnPortrait(position))
        return; // Item used on character, do not enter popup mode.

    // OK, enter popup mode!
    gameTimer->setPaused(true);
    holdingMouseRightButton = true;
}

void GameWindowHandler::OnMouseLeftUp() {
    if (pArcomageGame->_gameInProgress) {
        pArcomageGame->_gui->mouseRelease({.button = BUTTON_LEFT, .position = mouse->position()});
        return;
    }

    if (Gui *gui = Gui::active())
        gui->mouseRelease({.button = BUTTON_LEFT, .position = mouse->position()});
    if (!isHoldingMouseRightButton())
        back_to_game();
}

void GameWindowHandler::OnMouseRightUp() {
    if (pArcomageGame->_gameInProgress) {
        pArcomageGame->_gui->mouseRelease({.button = BUTTON_RIGHT, .position = mouse->position()});
    } else {
        back_to_game();
    }
}

void GameWindowHandler::OnMouseLeftDoubleClick(Pointi position) {
    OnMouseLeftClick(position, true);
}

void GameWindowHandler::OnMouseRightDoubleClick(Pointi position) {
    OnMouseRightClick(position);
}

void GameWindowHandler::OnMouseMove(Pointi position, Pointi relative, bool left_button, bool right_button) {
    if (pArcomageGame->_gameInProgress) {
        mouse->setPosition(position);
        PlatformMouseButtons buttons = left_button ? PlatformMouseButtons(BUTTON_LEFT) : PlatformMouseButtons();
        if (right_button)
            buttons |= BUTTON_RIGHT;
        pArcomageGame->_gui->mouseMove(position, buttons);
    } else {
        if (mouse) {
            mouse->setPosition(position);
            mouse->DoMouseLook(relative);
        }
        if (Gui *gui = Gui::active())
            gui->mouseMove(position, left_button ? PlatformMouseButtons(BUTTON_LEFT) : PlatformMouseButtons());
    }
}


extern InputAction currently_selected_action_for_binding;

/**
 * What the quick save key does: saves the game, except in the Arena. Outside the game, as in the main menu, it does
 * nothing.
 */
static void quickSave() {
    if (GetCurrentMenuID() != MENU_NONE)
        return;

    if (engine->_currentLoadedMapId == MAP_ARENA) {
        engine->_statusBar->setEvent(LSTR_NO_SAVING_IN_THE_ARENA);
        pAudioPlayer->playUISound(SOUND_error);
    } else {
        quickSaveGame();
    }
}

/**
 * What the quick load key does: loads the quick save in the game and in its Esc menu, and in the main menu and its
 * load screen, where there's an error sound when there's no quick save.
 */
static void quickLoad() {
    if (GetCurrentMenuID() == MENU_NONE) {
        quickLoadGame();
    } else if (GetCurrentMenuID() == MENU_MAIN) {
        std::string fileName = getCurrentQuickSave();
        if (ufs->exists(fmt::format("saves/{}", fileName))) {
            pAudioPlayer->playUISound(SOUND_StartMainChoice02);
            engine->_pendingLoadFileName = fileName;
            SetCurrentMenuID(MENU_LoadingProcInMainMenu);
            application->component<Fsm>()->requestTransition("quickLoadGame");
        } else {
            MM_DEBUG("No quick save could be found!");
            pAudioPlayer->playUISound(SOUND_error);
        }
    } else if (GetCurrentMenuID() == MENU_SAVELOAD) {
        static_cast<GUIWindow_Load *>(pGUIWindow_CurrentMenu.get())->quickLoad();
    }
}

void GameWindowHandler::OnKey(PlatformKey key) {
    if (!keyboardInputHandler || !keyboardActionMapping)
        return;

    if (keyboardActionMapping->isBound(INPUT_ACTION_TAKE_SCREENSHOT, key)) {
        OnScreenshot();
        return;
    } else if (keyboardActionMapping->isBound(INPUT_ACTION_TOGGLE_WINDOW_MODE, key)) {
        OnToggleWindowMode();
        return;
    } else if (keyboardActionMapping->isBound(INPUT_ACTION_TOGGLE_MOUSE_LOOK, key)) {
        if (current_screen_type == SCREEN_GAME)
            mouse->ToggleMouseLook();
        return;
    }

    if (currently_selected_action_for_binding != INPUT_ACTION_INVALID) {
        // we're setting a key binding in options
        keyboardInputHandler->ProcessTextInput(key, -1);
    } else if (pArcomageGame->_gameInProgress) {
        if (keyboardActionMapping->isBound(INPUT_ACTION_TOGGLE_WINDOW_MODE, key) && !pMovie_Track) {
            OnToggleWindowMode();
        } else {
            pArcomageGame->onKeyPress(key);
        }
    } else {
        pMediaPlayer->StopMovie();
        if (keyboardActionMapping->isBound(INPUT_ACTION_PARTY_CREATION_DONE, key)) {
            UI_OnKeyDown(key);
        } else if (keyboardActionMapping->isBound(INPUT_ACTION_ESCAPE, key)) {
            postCommand(escapeTopWindow, DEFERRED_CALL_INPUT);
        } else if (keyboardActionMapping->isBound(INPUT_ACTION_TOGGLE_WINDOW_MODE, key) && !pMovie_Track) {
            OnToggleWindowMode();
        } else if (keyboardActionMapping->isBound(INPUT_ACTION_OPEN_CONSOLE, key)) {
            engine->toggleOverlays();
        } else if (keyboardActionMapping->isBound(INPUT_ACTION_QUICK_SAVE, key) && current_screen_type == SCREEN_GAME) {
            postCommand(quickSave, DEFERRED_CALL_INPUT);
        } else if (keyboardActionMapping->isBound(INPUT_ACTION_QUICK_LOAD, key)) {
            postCommand(quickLoad, DEFERRED_CALL_INPUT);
        } else if (keyboardActionMapping->isBound(INPUT_ACTION_DIALOG_LEFT, key) || keyboardActionMapping->isBound(INPUT_ACTION_DIALOG_RIGHT, key)
            || keyboardActionMapping->isBound(INPUT_ACTION_DIALOG_UP, key) || keyboardActionMapping->isBound(INPUT_ACTION_DIALOG_DOWN, key)
            || keyboardActionMapping->isBound(INPUT_ACTION_DIALOG_PRESS, key)) {
            if (current_screen_type != SCREEN_GAME && current_screen_type != SCREEN_GAMEOVER_WINDOW)
                UI_OnKeyDown(key);
        }
    }
}

void GameWindowHandler::OnFocus() {
    assert(false);
}

void GameWindowHandler::OnFocusLost() {
    assert(false);
}

void GameWindowHandler::OnPaint() {
    if (render)
        render->Present();
}

void GameWindowHandler::OnActivated() {
    if (engineFlags & ENGINE_APP_INACTIVE) {
        // dword_4E98BC_bApplicationActive = 1;
        //        Resume video playback
        //          pMediaPlayer->
        //          if (pMovie_Track)
        //            pMediaPlayer->bPlaying_Movie = true;

        render->Reinitialize();

        engineFlags &= ~ENGINE_APP_INACTIVE;

        if (!pArcomageGame->_gameInProgress) {
            if (engineFlags & ENGINE_GAME_TIMER_PAUSED_BEFORE_DEACTIVATE) {
                engineFlags &= ~ENGINE_GAME_TIMER_PAUSED_BEFORE_DEACTIVATE;
            } else {
                gameTimer->setPaused(false);
            }
            if (engineFlags & ENGINE_ANIM_TIMER_PAUSED_BEFORE_DEACTIVATE) {
                engineFlags &= ~ENGINE_ANIM_TIMER_PAUSED_BEFORE_DEACTIVATE;
            } else {
                animTimer->setPaused(false);
            }
        }

        pAudioPlayer->resumeSounds();
        if (!GameOverNoSound && !pMovie_Track)  // continue an audio track
            pAudioPlayer->MusicResume();
    }
}

void GameWindowHandler::OnDeactivated() {
    if (!(engineFlags & ENGINE_APP_INACTIVE)) {
        // dword_4E98BC_bApplicationActive = 0;

        engineFlags |= ENGINE_APP_INACTIVE;
        if (gameTimer != nullptr) {
            if (gameTimer->isPaused()) {
                engineFlags |= ENGINE_GAME_TIMER_PAUSED_BEFORE_DEACTIVATE;
            } else {
                gameTimer->setPaused(true);
            }
        }

        if (animTimer != nullptr) {
            if (animTimer->isPaused()) {
                engineFlags |= ENGINE_ANIM_TIMER_PAUSED_BEFORE_DEACTIVATE;
            } else {
                animTimer->setPaused(true);
            }
        }

        if (pAudioPlayer) {
            pAudioPlayer->pauseAllSounds();
            pAudioPlayer->MusicPause();
        }
    }
}

void GameWindowHandler::OnToggleWindowMode() {
    PlatformWindowMode mode = window->windowMode();
    switch (mode) {
        case WINDOW_MODE_WINDOWED:
            mode = WINDOW_MODE_BORDERLESS;
            break;
        case WINDOW_MODE_BORDERLESS:
            mode = WINDOW_MODE_FULLSCREEN_BORDERLESS;
            break;
        case WINDOW_MODE_FULLSCREEN_BORDERLESS:
            mode = WINDOW_MODE_WINDOWED;
            break;
        default:
            assert(false); //should never get there.
            break;
    }

    window->setWindowMode(mode);
    engine->config->window.Mode.setValue(mode);
    if (mode == WINDOW_MODE_WINDOWED || mode == WINDOW_MODE_BORDERLESS) {
        window->resize({engine->config->window.Width.value(), engine->config->window.Height.value()});
        window->setPosition(std::get<1>(GetWindowConfigPosition(engine->config.get())));
    }
    render->Reinitialize();
}

void GameWindowHandler::handleKeyPress(PlatformKey key, PlatformModifiers mods, bool isAutoRepeat) {
    bool hotkeyHandled = OnChar(key, -1);

    if (!isAutoRepeat) // Do not use autorepeat for game actions, only for text input.
        OnKey(key);

    char c = PlatformKeyToChar(key, mods);

    // Skip the char call when a button hotkey already consumed the key, both calls fall through to
    // GUI_HandleHotkey and the button would be clicked twice.
    if (c != 0 && !hotkeyHandled)
        OnChar(key, c);
}

void GameWindowHandler::handleKeyRelease(PlatformKey key) {
    (void) key;
}

bool GameWindowHandler::keyPressEvent(const PlatformKeyEvent *event) {
    handleKeyPress(event->key, event->mods, event->isAutoRepeat);
    return false;
}

bool GameWindowHandler::keyReleaseEvent(const PlatformKeyEvent *event) {
    handleKeyRelease(event->key);
    return false;
}

bool GameWindowHandler::mouseMoveEvent(const PlatformMouseEvent *event) {
    OnMouseMove(render->MapToRender(event->pos), event->rel, event->buttons & BUTTON_LEFT, event->buttons & BUTTON_RIGHT);
    return false;
}

bool GameWindowHandler::mousePressEvent(const PlatformMouseEvent *event) {
    Pointi position = render->MapToRender(event->pos);
    if (event->button == BUTTON_LEFT) {
        if (event->isDoubleClick) {
            OnMouseLeftDoubleClick(position);
        } else {
            OnMouseLeftClick(position, false);
        }
    } else if (event->button == BUTTON_RIGHT) {
        if (event->isDoubleClick) {
            OnMouseRightDoubleClick(position);
        } else {
            OnMouseRightClick(position);
        }
    }
    return false;
}

bool GameWindowHandler::mouseReleaseEvent(const PlatformMouseEvent *event) {
    if (event->button == BUTTON_LEFT) {
        OnMouseLeftUp();
    } else if (event->button == BUTTON_RIGHT) {
        OnMouseRightUp();
    }
    return false;
}

bool GameWindowHandler::wheelEvent(const PlatformWheelEvent *event) {
    _wheelDelta += event->angleDelta.y;
    int notches = _wheelDelta / WHEEL_NOTCH;
    _wheelDelta -= notches * WHEEL_NOTCH;
    if (notches == 0 || pArcomageGame->_gameInProgress || !mouse)
        return false;
    if (Gui *gui = Gui::active())
        gui->wheel({.position = mouse->position(), .notches = notches});
    return false;
}

bool GameWindowHandler::moveEvent(const PlatformMoveEvent *event) {
    /* Remember window position after move. Move position event is also triggered on toggling fullscreen. And we should save current window position prior to entering fullscreen.
     * As entering fullscreen will forcefully move window to {0,0} position on current display. And we want to restore position prior to entering fullscreen and not {0,0} or startup one. */
    PlatformWindowMode mode = window->windowMode();
    if (mode == WINDOW_MODE_WINDOWED || mode == WINDOW_MODE_BORDERLESS) {
        Pointi pos = event->pos;
        auto [display, relativePos, wsize] = GetWindowRelativePosition(&pos);

        engine->config->window.PositionX.setValue(relativePos.x);
        engine->config->window.PositionY.setValue(relativePos.y);
        engine->config->window.Display.setValue(display);
    }
    return false;
}

bool GameWindowHandler::resizeEvent(const PlatformResizeEvent *event) {
    render->Reinitialize();
    PlatformWindowMode mode = window->windowMode();
    if (mode == WINDOW_MODE_WINDOWED || mode == WINDOW_MODE_BORDERLESS) {
        auto [display, relativePos, wsize] = GetWindowRelativePosition();

        engine->config->window.PositionX.setValue(relativePos.x);
        engine->config->window.PositionY.setValue(relativePos.y);

        engine->config->window.Width.setValue(wsize.w);
        engine->config->window.Height.setValue(wsize.h);
    }
    return false;
}

bool GameWindowHandler::activationEvent(const PlatformWindowEvent *event) {
    if (event->type == EVENT_WINDOW_ACTIVATE) {
        OnActivated();
    } else if (event->type == EVENT_WINDOW_DEACTIVATE) {
        OnDeactivated();
    }
    return false;
}

bool GameWindowHandler::closeEvent(const PlatformWindowEvent *event) {
    if (_closing)
        return false;
    _closing = true;

    // TODO(captainurist): That's a very convoluted way to exit the game, redo this properly once we have a unified
    //                     event loop.
    engineFlags &= ~ENGINE_APP_INACTIVE;
    component<EngineControlComponent>()->runControlRoutine([] (EngineController *game) {
        game->exitGame();
    });
    return false;
}

bool GameWindowHandler::gamepadConnectionEvent(const PlatformGamepadEvent *event) {
    MM_INFO("Gamepad {}, model='{}', serial='{}'",
            event->type == EVENT_GAMEPAD_CONNECTED ? "connected" : "disconnected",
            event->gamepad->model(), event->gamepad->serial());
    return false;
}

bool GameWindowHandler::gamepadKeyPressEvent(const PlatformGamepadKeyEvent *event) {
    handleKeyPress(event->key, 0, false);
    return false;
}

bool GameWindowHandler::gamepadKeyReleaseEvent(const PlatformGamepadKeyEvent *event) {
    handleKeyRelease(event->key);
    return false;
}

bool GameWindowHandler::gamepadAxisEvent(const PlatformGamepadAxisEvent *event) {
    PlatformKey key = event->axis;
    float value = event->value;

    // TODO(captainurist): this is temporary, we need separate axis enum and proper axis handling
    if (value < 0) {
        if (key == PlatformKey::KEY_GAMEPAD_LEFTSTICK_RIGHT) {
            key = PlatformKey::KEY_GAMEPAD_LEFTSTICK_LEFT;
        } else if (key == PlatformKey::KEY_GAMEPAD_RIGHTSTICK_RIGHT) {
            key = PlatformKey::KEY_GAMEPAD_RIGHTSTICK_LEFT;
        } else if (key == PlatformKey::KEY_GAMEPAD_LEFTSTICK_DOWN) {
            key = PlatformKey::KEY_GAMEPAD_LEFTSTICK_UP;
        } else if (key == PlatformKey::KEY_GAMEPAD_RIGHTSTICK_DOWN) {
            key = PlatformKey::KEY_GAMEPAD_RIGHTSTICK_UP;
        }

        value = -value;
    }

    // TODO: deadzone should be configurable and default should be lowered once we implement proper axis event processing.
    if (value >= 0.5) {
        handleKeyPress(key, 0, false);
    } else {
        handleKeyRelease(key);
    }

    return false;
}
