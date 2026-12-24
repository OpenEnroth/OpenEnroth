#include "GameWindowHandler.h"

#include <algorithm>
#include <memory>
#include <vector>
#include <tuple>
#include <string>
#include <utility>

#include "Arcomage/Arcomage.h"

#include "GUI/UI/UIPopup.h"

#include "Engine/Engine.h"
#include "Engine/SaveLoad.h"
#include "Engine/Resources/EngineFileSystem.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Components/Control/EngineControlComponent.h"
#include "Engine/Components/Control/EngineController.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/EngineIocContainer.h"
#include "Engine/Timer.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/UICharacter.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/UiPresentation.h"
#include "GUI/Widgets/Gui.h"

#include "Io/InputEnums.h"
#include "Io/KeyboardController.h"
#include "Io/KeyboardInputHandler.h"
#include "Io/Mouse.h"

#include "Media/Audio/AudioPlayer.h"
#include "Media/MediaPlayer.h"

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

void GameWindowHandler::OnMouseLeftClick(const PlatformMouseEvent *event) {
    if (!pArcomageGame->isInProgress()) // The house's movie waits under Arcomage.
        pMediaPlayer->StopMovie();

    if (current_screen_type != SCREEN_VIDEO && !isHoldingMouseRightButton() && !pGUIWindow_ScrollWindow)
        gui()->event(event);
}

void GameWindowHandler::OnMouseRightClick(const PlatformMouseEvent *event) {
    Pointi position = mouse->position();
    gui()->event(event);
    if (!activeWindow())
        return; // The menu that was open is about to close.
    if (pArcomageGame->isInProgress())
        return; // The house's movie and the popups wait under Arcomage.

    pMediaPlayer->StopMovie();

    // Decide here whether the right-press should enter "show popup" mode.
    if (current_screen_type == SCREEN_VIDEO || GetCurrentMenuID() == MENU_MAIN)
        return; // No popup mode on these screens.

    Sizei size = inputUiTransform().size;
    if (position.x < 1 || position.y < 1 || position.x > size.w - 2 || position.y > size.h - 2) {
        back_to_game(); // Explicit cancel via edge of screen.
        return;
    }

    // TODO(captainurist): `UI_OnMouseRightClick` is a mixed-concern dispatcher — it both draws popups and runs actions
    // (potion mixing, identify/repair, monster-id speech). It should be split into two functions: one for popup
    // rendering (called from `paintWindows()`) and one for press-time actions (called from here). When that split
    // happens, this `tryUseItemOnPortrait` call should be folded into the actions function so all "right-click
    // mutates something" paths sit alongside each other in the press handler.
    if (tryUseItemOnPortrait(position))
        return; // Item used on character, do not enter popup mode.

    // OK, enter popup mode!
    gameTimer->setPaused(true);
    holdingMouseRightButton = true;
}

extern InputAction currently_selected_action_for_binding;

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

        if (!pArcomageGame->isInProgress()) {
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

/**
 * @return                              Whether a game runs. The main menu, party creation, Arcomage and the final
 *                                      certificate have trees of their own.
 */
static bool isGameScreenActive() {
    GUIWindow *base = baseWindow();
    return base && base == gameScreen();
}

bool GameWindowHandler::handleKeyPress(const PlatformKeyEvent *event) {
    if (!keyboardInputHandler || !keyboardActionMapping)
        return true;

    bool textInput = keyboardInputHandler->ProcessTextInput(event->key, -1);
    if (char text = PlatformKeyToChar(event->key, event->mods))
        keyboardInputHandler->ProcessTextInput(PlatformKey::KEY_CHAR, text);
    if (event->isAutoRepeat || handleCommandKey(event->key) || textInput)
        return true;

    if (!pArcomageGame->isInProgress()) // The house's movie waits under Arcomage.
        pMediaPlayer->StopMovie();
    if (current_screen_type == SCREEN_VIDEO)
        return true;
    if (gui()->event(event))
        return true;

    if (keyboardActionMapping->isBound(INPUT_ACTION_OPEN_CONSOLE, event->key)) {
        engine->toggleOverlays();
    } else {
        handleQuickSaveKeys(event->key);
    }
    return false;
}

void GameWindowHandler::updateGamepadKey(PlatformKey key, bool isDown) {
    if (isDown == _heldGamepadKeys.contains(key))
        return;
    PlatformKeyEvent event;
    event.type = isDown ? EVENT_KEY_PRESS : EVENT_KEY_RELEASE;
    event.window = window;
    event.key = key;
    if (isDown) {
        _heldGamepadKeys.insert(key);
        handleKeyPress(&event);
    } else {
        _heldGamepadKeys.erase(key);
        gui()->event(&event);
    }
}

PlatformMouseEvent GameWindowHandler::atCursor(const PlatformMouseEvent *event) const {
    PlatformMouseEvent result = *event;
    result.pos = mouse->pixel();
    return result;
}

bool GameWindowHandler::handleCommandKey(PlatformKey key) {
    if (keyboardActionMapping->isBound(INPUT_ACTION_TAKE_SCREENSHOT, key)) {
        OnScreenshot();
    } else if (keyboardActionMapping->isBound(INPUT_ACTION_TOGGLE_WINDOW_MODE, key)) {
        OnToggleWindowMode();
    } else if (keyboardActionMapping->isBound(INPUT_ACTION_TOGGLE_MOUSE_LOOK, key)) {
        if (current_screen_type == SCREEN_GAME)
            mouse->ToggleMouseLook();
    } else {
        return false;
    }
    return true;
}

static void quickSave() {
    if (engine->_currentLoadedMapId == MAP_ARENA) {
        engine->_statusBar->setEvent(LSTR_NO_SAVING_IN_THE_ARENA);
        pAudioPlayer->playUISound(SOUND_error);
    } else {
        quickSaveGame();
    }
}

void GameWindowHandler::handleQuickSaveKeys(PlatformKey key) {
    if (!isGameScreenActive())
        return;

    if (keyboardActionMapping->isBound(INPUT_ACTION_QUICK_SAVE, key)) {
        if (current_screen_type == SCREEN_GAME)
            quickSave();
    } else if (keyboardActionMapping->isBound(INPUT_ACTION_QUICK_LOAD, key)) {
        quickLoadGame();
    }
}

bool GameWindowHandler::keyPressEvent(const PlatformKeyEvent *event) {
    bool taken = handleKeyPress(event);
    if (event->isAutoRepeat || !keyboardInputHandler)
        return false;

    keyboardInputHandler->setTakenByInterface(event->key, taken);
    if (!taken && gameScreen() && gui()->isLive(gameScreen()->page()))
        keyboardInputHandler->pressKey(event->key);
    return false;
}

bool GameWindowHandler::keyReleaseEvent(const PlatformKeyEvent *event) {
    gui()->event(event);
    return false;
}

bool GameWindowHandler::mouseMoveEvent(const PlatformMouseEvent *event) {
    mouse->setPixel(event->pos);
    if (!pArcomageGame->isInProgress())
        mouse->DoMouseLook(event->rel);
    PlatformMouseEvent move = atCursor(event);
    gui()->event(&move);
    return false;
}

bool GameWindowHandler::mousePressEvent(const PlatformMouseEvent *event) {
    mouse->setPixel(event->pos);
    PlatformMouseEvent press = atCursor(event);
    if (event->button == BUTTON_LEFT) {
        OnMouseLeftClick(&press);
    } else if (event->button == BUTTON_RIGHT) {
        OnMouseRightClick(&press);
    }
    return false;
}

bool GameWindowHandler::mouseReleaseEvent(const PlatformMouseEvent *event) {
    mouse->setPixel(event->pos);
    PlatformMouseEvent release = atCursor(event);
    gui()->event(&release);
    if (event->button == BUTTON_RIGHT || (event->button == BUTTON_LEFT && !isHoldingMouseRightButton()))
        back_to_game();
    return false;
}

bool GameWindowHandler::wheelEvent(const PlatformWheelEvent *event) {
    gui()->event(event);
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
        gui()->event(event);
        _heldGamepadKeys.clear();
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
    updateGamepadKey(event->key, true);
    return false;
}

bool GameWindowHandler::gamepadKeyReleaseEvent(const PlatformGamepadKeyEvent *event) {
    updateGamepadKey(event->key, false);
    return false;
}

/**
 * @param axis                          Axis of a gamepad.
 * @return                              Key for the axis' negative half, or `KEY_NONE` if it has only one half.
 */
static PlatformKey negativeAxisKey(PlatformKey axis) {
    switch (axis) {
    case PlatformKey::KEY_GAMEPAD_LEFTSTICK_RIGHT:
        return PlatformKey::KEY_GAMEPAD_LEFTSTICK_LEFT;
    case PlatformKey::KEY_GAMEPAD_RIGHTSTICK_RIGHT:
        return PlatformKey::KEY_GAMEPAD_RIGHTSTICK_LEFT;
    case PlatformKey::KEY_GAMEPAD_LEFTSTICK_DOWN:
        return PlatformKey::KEY_GAMEPAD_LEFTSTICK_UP;
    case PlatformKey::KEY_GAMEPAD_RIGHTSTICK_DOWN:
        return PlatformKey::KEY_GAMEPAD_RIGHTSTICK_UP;
    default:
        return PlatformKey::KEY_NONE;
    }
}

bool GameWindowHandler::gamepadAxisEvent(const PlatformGamepadAxisEvent *event) {
    // TODO(captainurist): this is temporary, we need separate axis enum and proper axis handling
    // TODO: deadzone should be configurable and default should be lowered once we implement proper axis event processing.
    updateGamepadKey(event->axis, event->value >= 0.5);
    if (PlatformKey key = negativeAxisKey(event->axis); key != PlatformKey::KEY_NONE)
        updateGamepadKey(key, event->value <= -0.5);
    return false;
}
