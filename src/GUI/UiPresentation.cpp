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

/**
 * @param window                        Window that has a widget tree.
 * @return                              Layout the window's tree is drawn in.
 */
static UiTransform windowUiTransform(const GUIWindow *window) {
    Sizei size = render->GetPresentDimensions();
    if (!window->scalesInWholeSteps())
        return screenUiTransform(size);
    return engine->config->graphics.NewUi.value() ? integerUiTransform(size) : extendedLegacyUiTransform(size);
}

static void layOut(Gui *gui, const UiTransform &transform) {
    Gui::setPresented(gui);
    render->setUiTransform(transform);
    gui->layout(transform.size);
    gui->updateHover(mouse->position());
}

void updateUiPresentation() {
    GUIWindow *active = activeWindow();
    if (!active) {
        Gui::setPresented(nullptr);
        updateFullScreenUiPresentation();
        return;
    }

    layOut(active->gui(), windowUiTransform(active));
}

void updateFullScreenUiPresentation() {
    render->setUiTransform(screenUiTransform(render->GetPresentDimensions()));
}

Gui *activeGui() {
    GUIWindow *active = activeWindow();
    if (!active)
        return nullptr;

    Gui *gui = active->gui();
    if (gui != Gui::presented()) {
        UiTransform transform = render->uiTransform();
        layOut(gui, windowUiTransform(active));
        render->setUiTransform(transform);
    }
    return gui;
}

void relayoutPresentedGui() {
    Gui *gui = Gui::presented();
    if (!gui)
        return;
    UiTransform transform = render->uiTransform();
    render->setUiTransform(render->presentedUiTransform()); // Screens read it while they lay their trees out.
    gui->relayout();
    render->setUiTransform(transform);
}
