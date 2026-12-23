#include "UiPresentation.h"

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

static void layOut(Gui *gui, const UiTransform &transform) {
    gui->layout(transform);
    gui->updateHover(mouse->position());
}

void updateUiPresentation() {
    Gui *gui = activeGui();
    if (!gui) {
        if (Gui *old = Gui::laidOut())
            old->unplace();
        updateFullScreenUiPresentation();
        return;
    }

    layOut(gui, guiUiTransform(gui));
    render->setUiTransform(gui->uiTransform());
}

void updateFullScreenUiPresentation() {
    render->setUiTransform(screenUiTransform(render->GetPresentDimensions()));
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
    if (gui->needsLayout() || gui->uiTransform() != transform)
        layOut(gui, transform);
}

const UiTransform &inputUiTransform() {
    Gui *gui = Gui::laidOut();
    return gui ? gui->uiTransform() : render->presentedUiTransform();
}
