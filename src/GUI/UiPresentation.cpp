#include "UiPresentation.h"

#include <functional>

#include "Application/GameConfig.h"

#include "Engine/Engine.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/GUIWindow.h"
#include "GUI/Widgets/Gui.h"

#include "Io/Mouse.h"

static UiTransform screenUiTransform(Sizei window) {
    return engine->config->graphics.NewUi.value() ? fullUiTransform(window) : legacyUiTransform(window);
}

static UiTransform guiUiTransform(const Gui *gui) {
    Sizei size = render->GetPresentDimensions();
    if (!gui->scalesInWholeSteps())
        return screenUiTransform(size);
    return engine->config->graphics.NewUi.value() ? integerUiTransform(size) : extendedLegacyUiTransform(size);
}

void updateUiPresentation() {
    Gui *gui = activeGui();
    if (!gui) {
        if (Gui *old = Gui::laidOut())
            old->unplace();
        updateFullScreenUiPresentation();
        return;
    }

    gui->updateWidgets();
    layOutActiveGui();
    gui->updateHover(mouse->position()); // Widgets also start and stop taking the mouse without a layout.
    render->setUiTransform(gui->uiTransform());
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

Gui *activeGui() {
    GUIWindow *window = activeWindow();
    return window ? window->gui() : nullptr;
}

void layOutActiveGui() {
    Gui *gui = activeGui();
    if (!gui)
        return;
    UiTransform transform = guiUiTransform(gui);
    if (!gui->needsLayout(transform))
        return;
    gui->layout(transform);
    gui->updateHover(mouse->position());
}

const UiTransform &inputUiTransform() {
    Gui *gui = Gui::laidOut();
    return gui ? gui->uiTransform() : render->presentedUiTransform();
}
