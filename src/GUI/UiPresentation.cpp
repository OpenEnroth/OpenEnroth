#include "UiPresentation.h"

#include <functional>

#include "Application/GameConfig.h"

#include "Engine/Engine.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/GUIWindow.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/Layer.h"

#include "Io/Mouse.h"

static UiTransform screenUiTransform(Sizei window) {
    return engine->config->graphics.NewUi.value() ? fullUiTransform(window) : legacyUiTransform(window);
}

static Gui programGui;

Gui &gui() {
    return programGui;
}

static UiTransform guiUiTransform() {
    Sizei size = render->GetPresentDimensions();
    if (!gui().baseLayer()->scalesInWholeSteps())
        return screenUiTransform(size);
    return engine->config->graphics.NewUi.value() ? integerUiTransform(size) : extendedLegacyUiTransform(size);
}

void updateUiPresentation() {
    if (!gui().baseLayer()) {
        if (gui().laidOutLayer())
            gui().unplace();
        updateFullScreenUiPresentation();
        return;
    }

    gui().updateWidgets();
    layOutGui();
    gui().updateHover(mouse->position()); // Widgets also start and stop taking the mouse without a layout.
    render->setUiTransform(gui().uiTransform());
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

void layOutGui() {
    if (!gui().baseLayer())
        return;
    UiTransform transform = guiUiTransform();
    if (!gui().needsLayout(transform))
        return;
    gui().layout(transform);
    gui().updateHover(mouse->position());
}

const UiTransform &inputUiTransform() {
    return gui().laidOutLayer() ? gui().uiTransform() : render->presentedUiTransform();
}
