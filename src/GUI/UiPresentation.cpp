#include "UiPresentation.h"

#include <functional>

#include "Application/GameConfig.h"

#include "Engine/Engine.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/GUIWindow.h"
#include "GUI/Widgets/Gui.h"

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

void drawBlackBackground() {
    render->ClearTarget();
}

void keepLastFrame() {}

void presentFrame(const std::function<void()> &drawUnder, const std::function<void()> &drawOver) {
    updateUiPresentation();
    drawUnder();
    render->BeginScene2D();
    paintWindows();
    if (drawOver)
        drawOver();
    render->Present();
}

const UiTransform &inputUiTransform() {
    return baseWindow() && gui()->isLaidOut() ? gui()->uiTransform() : render->presentedUiTransform();
}
