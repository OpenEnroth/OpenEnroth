#include "UiPresentation.h"

#include "Application/GameConfig.h"

#include "Engine/Engine.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/GUIWindow.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/GuiTimer.h"

#include "Io/Mouse.h"

static UiTransform screenUiTransform(Sizei window) {
    return engine->config->graphics.NewUi.value() ? fullUiTransform(window) : legacyUiTransform(window);
}

static void updateGuiPresentation(Gui *gui, const UiTransform &transform) {
    Gui::setActive(gui);
    render->setUiTransform(transform);
    gui->layout(transform.size);
    gui->updateHover(mouse->position());
    GuiTimer::runTimers();
}

void updateUiPresentation() {
    GUIWindow *top = topScreenWindow();
    Gui *gui = top ? top->gui() : nullptr;
    if (!gui) {
        Gui::setActive(nullptr);
        updateFullScreenUiPresentation();
        return;
    }

    updateGuiPresentation(gui, screenUiTransform(render->GetPresentDimensions()));
}

void updateFullScreenUiPresentation() {
    render->setUiTransform(screenUiTransform(render->GetPresentDimensions()));
}

void updateWholeScaleUiPresentation(Gui *gui) {
    Sizei window = render->GetPresentDimensions();
    updateGuiPresentation(gui, engine->config->graphics.NewUi.value() ? integerUiTransform(window) : fullUiTransform(window));
}

void relayoutPresentedGui() {
    Gui *gui = Gui::active();
    if (!gui)
        return;
    UiTransform transform = render->uiTransform();
    render->setUiTransform(render->presentedUiTransform()); // Screens read it while they lay their trees out.
    gui->relayout();
    render->setUiTransform(transform);
}
