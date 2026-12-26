#include "GameWindowHandler.h"

#include <algorithm>
#include <memory>
#include <vector>
#include <tuple>
#include <string>
#include <utility>

#include "Arcomage/Arcomage.h"

#include "GUI/GUIEnums.h"
#include "GUI/Screens/OpenScreens.h"
#include "GUI/Widgets/PopupFilter.h"

#include "Engine/Engine.h"
#include "Engine/Resources/EngineFileSystem.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/EngineIocContainer.h"
#include "Engine/Timer.h"

#include "GUI/Toolkit/Gui.h"
#include "GUI/UiPresentation.h"

#include "Io/KeyboardInputHandler.h"
#include "Io/Mouse.h"

#include "Media/Audio/AudioPlayer.h"
#include "Media/MediaPlayer.h"

#include "Library/Image/Png.h"
#include "Library/Logger/Logger.h"
#include "Library/Platform/Application/PlatformApplication.h"
#include "Library/Platform/Interface/PlatformGamepad.h"

#include "Utility/Streams/FileOutputStream.h"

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
        updateRenderSize();

        engineFlags &= ~ENGINE_APP_INACTIVE;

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

        pAudioPlayer->resumeSounds();
        if (!GameOverNoSound && !pMovie_Track && !pMovieWindow)  // continue an audio track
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
    updateRenderSize();
}

void GameWindowHandler::updateRenderSize() {
    render->Reinitialize();
    PlatformResizeEvent resize;
    resize.type = EVENT_WINDOW_RESIZE;
    resize.window = window;
    resize.size = render->GetPresentDimensions();
    gui()->event(&resize);
}

PlatformMouseEvent GameWindowHandler::atCursor(const PlatformMouseEvent *event) const {
    PlatformMouseEvent result = *event;
    result.pos = mouse->position();
    return result;
}

bool GameWindowHandler::handleGlobalKey(PlatformKey key, bool isAutoRepeat) {
    if (keyboardActionMapping->isBound(INPUT_ACTION_TAKE_SCREENSHOT, key)) {
        if (!isAutoRepeat)
            OnScreenshot();
        return true;
    } else if (keyboardActionMapping->isBound(INPUT_ACTION_TOGGLE_WINDOW_MODE, key)) {
        if (!isAutoRepeat)
            OnToggleWindowMode();
        return true;
    }
    return false;
}

bool GameWindowHandler::keyPressEvent(const PlatformKeyEvent *event) {
    if (handleGlobalKey(event->key, event->isAutoRepeat))
        return true;
    if (gui()->event(event))
        return true;
    if (event->isAutoRepeat || !keyboardActionMapping->isBound(INPUT_ACTION_OPEN_CONSOLE, event->key))
        return false;
    engine->toggleOverlays();
    return true;
}

bool GameWindowHandler::keyReleaseEvent(const PlatformKeyEvent *event) {
    return gui()->event(event);
}

/**
 * Passes an event to the popups. The game stands still while the right button is held for them on the game screen.
 *
 * @param event                         Event that the interface has seen.
 */
static void sendToPopups(const PlatformEvent *event) {
    bool wasHeld = popupFilter()->isHeld();
    popupFilter()->event(event);
    if (currentScreenType() != SCREEN_GAME)
        return;

    if (popupFilter()->isHeld()) {
        gameTimer->setPaused(true);
    } else if (wasHeld && !pGUIWindow_CastTargetedSpell) {
        gameTimer->setPaused(false);
    }
}

bool GameWindowHandler::mouseMoveEvent(const PlatformMouseEvent *event) {
    mouse->setPosition(event->pos);
    if (!pArcomageGame->isInProgress())
        mouse->DoMouseLook(event->rel);
    PlatformMouseEvent move = atCursor(event);
    gui()->event(&move);
    sendToPopups(&move);
    return false;
}

bool GameWindowHandler::mousePressEvent(const PlatformMouseEvent *event) {
    mouse->setPosition(event->pos);
    PlatformMouseEvent press = atCursor(event);
    if (event->button == BUTTON_LEFT && (popupFilter()->popup() || (popupFilter()->isHeld() && currentScreenType() == SCREEN_GAME)))
        return false; // A click does nothing on a popup, and nothing in the world while a held right button stops the time.
    if (!gui()->event(&press))
        sendToPopups(&press);
    return false;
}

bool GameWindowHandler::mouseReleaseEvent(const PlatformMouseEvent *event) {
    mouse->setPosition(event->pos);
    PlatformMouseEvent release = atCursor(event);
    gui()->event(&release);
    sendToPopups(&release);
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
    updateRenderSize();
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
        gui()->event(event);
        sendToPopups(event); // Lets go of the right button, which starts the time again, so it comes before `OnDeactivated()` stops the time.
        OnDeactivated();
    }
    return false;
}

bool GameWindowHandler::closeEvent(const PlatformWindowEvent *event) {
    _isClosing = true;
    return false;
}

bool GameWindowHandler::gamepadConnectionEvent(const PlatformGamepadEvent *event) {
    MM_INFO("Gamepad {}, model='{}', serial='{}'",
            event->type == EVENT_GAMEPAD_CONNECTED ? "connected" : "disconnected",
            event->gamepad->model(), event->gamepad->serial());
    return false;
}
