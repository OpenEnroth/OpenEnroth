#include "UiPresentation.h"

#include <algorithm>

#include "Application/GameConfig.h"

#include "Engine/Engine.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"

#include "GUI/GUIWindow.h"
#include "GUI/Widgets/Gui.h"

#include "Io/Mouse.h"

void updateUiPresentation() {
    auto top = std::ranges::find_if(lWindowList, [](GUIWindow *window) { return !window->drawsOverScreenBelow(); });
    Gui *gui = top == lWindowList.end() ? nullptr : (*top)->gui();
    Gui::setActive(gui);

    if (top == lWindowList.end()) {
        updateFullScreenUiPresentation();
        return;
    }

    if (!gui) {
        pViewport = LEGACY_VIEWPORT;
        return;
    }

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
