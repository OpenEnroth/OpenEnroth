#include "UiPresentation.h"

#include <cassert>

#include "Application/GameConfig.h"

#include "Engine/Engine.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/GUIWindow.h"
#include "GUI/Widgets/Gui.h"

#include "Io/Mouse.h"

void updateUiPresentation() {
    GUIWindow *top = topScreenWindow();
    Gui *gui = top ? top->gui() : nullptr;
    Gui::setActive(gui);

    if (!top) {
        updateFullScreenUiPresentation();
        return;
    }
    assert(gui); // Every window that shows a screen has a widget tree.

    Sizei window = render->GetPresentDimensions();
    UiTransform transform = engine->config->graphics.NewUi.value() ? fullUiTransform(window) : legacyUiTransform(window);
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
