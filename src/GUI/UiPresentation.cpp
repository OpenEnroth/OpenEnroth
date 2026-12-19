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

void updateUiPresentation() {
    GUIWindow *top = topScreenWindow();
    Gui *gui = top ? top->gui() : nullptr;
    Gui::setActive(gui);

    if (!gui) {
        updateFullScreenUiPresentation();
        return;
    }

    UiTransform transform = screenUiTransform(render->GetPresentDimensions());
    render->setUiTransform(transform);
    gui->layout(transform.size);
    gui->updateHover(mouse->position());
}

void updateFullScreenUiPresentation() {
    render->setUiTransform(screenUiTransform(render->GetPresentDimensions()));
}

void updateWholeScaleUiPresentation() {
    Sizei window = render->GetPresentDimensions();
    render->setUiTransform(engine->config->graphics.NewUi.value() ? integerUiTransform(window) : legacyUiTransform(window));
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
