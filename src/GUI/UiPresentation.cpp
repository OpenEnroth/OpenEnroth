#include "UiPresentation.h"

#include <functional>

#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/Screens/GameScreen.h"
#include "GUI/Screens/OpenScreens.h"
#include "GUI/Screens/Screen.h"
#include "GUI/Toolkit/Gui.h"

#include "Io/Mouse.h"

#include "Media/MediaPlayer.h"

static Gui *programGui = nullptr;
static PopupFilter *programPopupFilter = nullptr;

Gui *gui() {
    return programGui;
}

void setGui(Gui *gui) {
    programGui = gui;
}

PopupFilter *popupFilter() {
    return programPopupFilter;
}

void setPopupFilter(PopupFilter *popupFilter) {
    programPopupFilter = popupFilter;
}

const Widget *popupView() {
    return gameScreen() && baseScreen() == gameScreen() ? gameScreen()->viewCenter() : gui()->root();
}

static void layOutGui() {
    gui()->update();
    gui()->layoutIfDirty();
}

/**
 * Paints the interface, see `Gui::paint()`, and the debug text over the game screen.
 */
static void paintScreens() {
    if (baseScreen())
        gui()->paint(render);
    if (baseScreen() == gameScreen())
        engine->drawDebugText();
}

void presentFrame() {
    layOutGui();
    if (gameScreen() && gameScreen()->isWorldShown() && !pMovie_Track) {
        engine->drawWorld();
    } else {
        render->ClearTarget();
    }
    render->BeginScene2D();
    paintScreens();
    if (!baseScreen() || baseScreen()->showsCursor()) {
        mouse->DrawCursor();
    } else {
        platform->setCursorShown(false);
    }
    engine->drawOverlay();
    render->Present();
}

void presentOverLastFrame(const std::function<void()> &drawOver) {
    layOutGui();
    render->BeginScene2D();
    paintScreens();
    if (drawOver)
        drawOver();
    render->Present();
}
