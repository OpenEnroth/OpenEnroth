#include "GameWindowHandler.h"

#include <algorithm>
#include <vector>
#include <tuple>
#include <string>

#include "Arcomage/Arcomage.h"

#include "GUI/UI/UIPopup.h"

#include "Engine/Commands.h"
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
#include "GUI/Widgets/Widget.h"

#include "Io/AutoRepeat.h"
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

bool GameWindowHandler::event(const PlatformEvent *event) {
    layOutActiveGui();
    return PlatformEventFilter::event(event);
}

void GameWindowHandler::OnMouseLeftClick(bool isDoubleClick) {
    if (!pArcomageGame->isInProgress()) // The house's movie waits under Arcomage.
        pMediaPlayer->StopMovie();

    mouse->UI_OnMouseLeftClick(isDoubleClick);
}

void GameWindowHandler::OnMouseRightClick() {
    Pointi position = mouse->position();
    if (Gui *gui = activeGui())
        gui->mousePress(BUTTON_RIGHT, position);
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

void GameWindowHandler::OnMouseLeftUp() {
    if (Gui *gui = activeGui())
        gui->mouseRelease(BUTTON_LEFT, mouse->position());
    if (!isHoldingMouseRightButton())
        back_to_game();
}

void GameWindowHandler::OnMouseRightUp() {
    if (Gui *gui = activeGui())
        gui->mouseRelease(BUTTON_RIGHT, mouse->position());
    back_to_game();
}

void GameWindowHandler::OnMouseMove(Pointi relative, PlatformMouseButtons buttons) {
    if (!pArcomageGame->isInProgress())
        mouse->DoMouseLook(relative);
    if (Gui *gui = activeGui())
        gui->mouseMove(mouse->position(), buttons);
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

void GameWindowHandler::handleKeyPress(PlatformKey key, PlatformModifiers mods, bool isAutoRepeat) {
    if (!keyboardInputHandler || !keyboardActionMapping)
        return;

    bool waitsForBinding = currently_selected_action_for_binding != INPUT_ACTION_INVALID;
    bool textInput = keyboardInputHandler->ProcessTextInput(key, -1);
    char text = PlatformKeyToChar(key, mods);
    if (text != 0)
        keyboardInputHandler->ProcessTextInput(PlatformKey::KEY_CHAR, text);
    if (!isAutoRepeat && handleCommandKey(key))
        return;
    if (waitsForBinding)
        return; // The key options took the key as the binding they waited for.

    if (!isAutoRepeat && !pArcomageGame->isInProgress()) // The house's movie waits under Arcomage.
        pMediaPlayer->StopMovie();
    if (!isAutoRepeat && !textInput)
        handleInventoryKey(key);
    Gui *gui = activeGui();
    if (gui && gui->keyPress({.key = key, .text = text, .isAutoRepeat = isAutoRepeat, .isTextInput = textInput}))
        return;
    if (isAutoRepeat)
        return;

    if (keyboardActionMapping->isBound(INPUT_ACTION_OPEN_CONSOLE, key)) {
        engine->toggleOverlays();
    } else if (!textInput) {
        handleQuickSaveKeys(key);
    }
}

void GameWindowHandler::startRepeating(PlatformKey key, PlatformModifiers mods) {
    for (auto &[otherKey, held] : _heldKeys)
        if (!keyboardActionMapping->isBound(INPUT_ACTION_NEXT_CHAR, otherKey) && !keyboardActionMapping->isBound(INPUT_ACTION_INTERACT, otherKey))
            held.repeatTimer.stop();

    auto [pos, isNew] = _heldKeys.try_emplace(key);
    HeldKey &held = pos->second;
    held.mods = mods;
    if (isNew) {
        held.repeatTimer.timeout().connect(&held.repeatTimer, [this, key, &held] {
            if (!component<KeyboardController>()->isKeyDownThisFrame(key)) {
                held.repeatTimer.stop();
            } else if (!keyboardInputHandler->isTextInputActive()) {
                handleKeyPress(key, held.mods, true);
            }
        });
    }
    held.repeatTimer.start(AUTO_REPEAT_DELAY, AUTO_REPEAT_INTERVAL);
}

void GameWindowHandler::handleKeyRelease(PlatformKey key) {
    (void) key;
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

/**
 * @return                              Whether a game runs. The main menu, party creation, Arcomage and the final
 *                                      certificate have trees of their own.
 */
static bool isGameScreenActive() {
    Gui *gui = activeGui();
    return gui && gui == gameScreen();
}

void GameWindowHandler::handleInventoryKey(PlatformKey key) {
    if (!isGameScreenActive() || current_screen_type != SCREEN_GAME || gameTimer->isPaused())
        return;
    if (!keyboardActionMapping->isBound(INPUT_ACTION_OPEN_INVENTORY, key))
        return;
    postCommand([] { postCommand(openInventory, DEFERRED_CALL_INPUT | DEFERRED_CALL_NEXT_FRAME); }, {}); // After the quick spell, whose key is polled later in the frame.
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
            postCommand(quickSave, DEFERRED_CALL_INPUT);
    } else if (keyboardActionMapping->isBound(INPUT_ACTION_QUICK_LOAD, key)) {
        postCommand(quickLoadGame, DEFERRED_CALL_INPUT);
    }
}

bool GameWindowHandler::keyPressEvent(const PlatformKeyEvent *event) {
    if (!keyboardInputHandler || !keyboardActionMapping)
        return false;
    if (!event->isAutoRepeat) {
        handleKeyPress(event->key, event->mods, false);
        startRepeating(event->key, event->mods);
    } else if (keyboardInputHandler->isTextInputActive()) {
        handleKeyPress(event->key, event->mods, true);
    }
    return false;
}

bool GameWindowHandler::keyReleaseEvent(const PlatformKeyEvent *event) {
    handleKeyRelease(event->key);
    return false;
}

bool GameWindowHandler::mouseMoveEvent(const PlatformMouseEvent *event) {
    mouse->setPixel(event->pos);
    OnMouseMove(event->rel, event->buttons);
    return false;
}

bool GameWindowHandler::mousePressEvent(const PlatformMouseEvent *event) {
    mouse->setPixel(event->pos);
    if (event->button == BUTTON_LEFT) {
        OnMouseLeftClick(event->isDoubleClick);
    } else if (event->button == BUTTON_RIGHT) {
        OnMouseRightClick();
    }
    return false;
}

bool GameWindowHandler::mouseReleaseEvent(const PlatformMouseEvent *event) {
    mouse->setPixel(event->pos);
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
    if (notches == 0 || !mouse)
        return false;
    if (Gui *gui = activeGui())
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
