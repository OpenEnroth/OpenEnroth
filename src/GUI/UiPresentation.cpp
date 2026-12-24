#include "UiPresentation.h"

#include <functional>

#include "Application/GameConfig.h"

#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/UIGameScreen.h"
#include "GUI/Widgets/Gui.h"

#include "Io/Mouse.h"

#include "Media/MediaPlayer.h"

static UiTransform screenUiTransform(Sizei window) {
    return engine->config->graphics.NewUi.value() ? fullUiTransform(window) : legacyUiTransform(window);
}

static Gui programGui;

Gui *gui() {
    return &programGui;
}

static UiTransform guiUiTransform() {
    Sizei size = render->GetPresentDimensions();
    if (!baseWindow()->scalesInWholeSteps())
        return screenUiTransform(size);
    return engine->config->graphics.NewUi.value() ? integerUiTransform(size) : extendedLegacyUiTransform(size);
}

static void updateUiPresentation() {
    if (!baseWindow()) {
        updateFullScreenUiPresentation();
        return;
    }

    gui()->update();
    gui()->layoutIfDirty(guiUiTransform());
    render->setUiTransform(gui()->uiTransform());
}

void updateFullScreenUiPresentation() {
    render->setUiTransform(screenUiTransform(render->GetPresentDimensions()));
}

void presentFrame() {
    updateUiPresentation();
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
    updateUiPresentation();
    render->BeginScene2D();
    paintWindows();
    if (drawOver)
        drawOver();
    render->Present();
}

const UiTransform &inputUiTransform() {
    return baseWindow() && gui()->isLaidOut() ? gui()->uiTransform() : render->presentedUiTransform();
}
