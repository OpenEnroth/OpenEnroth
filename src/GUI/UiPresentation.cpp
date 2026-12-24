#include "UiPresentation.h"

#include <functional>

#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/Widgets/Gui.h"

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

static void layOutGui() {
    gui()->update();
    gui()->layoutIfDirty();
}

void presentFrame() {
    layOutGui();
    if (gameScreen() && gameScreen()->isWorldShown() && !pMovie_Track) {
        engine->drawWorld();
    } else {
        render->ClearTarget();
    }
    render->BeginScene2D();
    paintWindows();
    if (!baseWindow() || baseWindow()->showsCursor()) {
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
    paintWindows();
    if (drawOver)
        drawOver();
    render->Present();
}
