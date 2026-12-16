#include "UiPresentation.h"

#include "Application/GameConfig.h"

#include "Engine/Engine.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"

#include "GUI/GUIWindow.h"
#include "GUI/Widgets/Gui.h"

#include "Io/Mouse.h"

void updateUiPresentation() {
    Gui *gui = nullptr;
    bool anyWindow = false;
    bool everyWindowHasTree = true;
    for (GUIWindow *window : lWindowList) { // Topmost first.
        if (window->drawsOverScreenBelow())
            continue;
        anyWindow = true;
        Gui *windowGui = window->gui();
        if (!gui)
            gui = windowGui;
        if (!windowGui)
            everyWindowHasTree = false;
    }
    Gui::setActive(gui);

    if (!anyWindow) {
        updateFullScreenUiPresentation();
        return;
    }

    if (!gui) {
        pViewport = LEGACY_VIEWPORT;
        return;
    }

    Sizei window = render->GetPresentDimensions();
    bool resizable = everyWindowHasTree && engine->config->graphics.NewUi.value();
    UiTransform transform = resizable ? fullUiTransform(window) : legacyUiTransform(window);
    render->setUiTransform(transform);
    gui->layout(transform.size);
    gui->updateHover(mouse->position());
}

void updateFullScreenUiPresentation() {
    Sizei window = render->GetPresentDimensions();
    render->setUiTransform(engine->config->graphics.NewUi.value() ? fullUiTransform(window) : legacyUiTransform(window));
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
