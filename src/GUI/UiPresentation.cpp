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
    bool topmost = true; // Whether the tree is the one of the window on top.
    for (GUIWindow *window : lWindowList) { // Topmost first.
        if (window->isPressedButton())
            continue;
        gui = window->gui();
        if (gui)
            break;
        topmost = false;
    }
    Gui::setActive(gui);

    if (!gui) {
        pViewport = LEGACY_VIEWPORT;
        return;
    }

    // A window without a tree draws in the vanilla layout over the tree of the window under it.
    Sizei window = render->GetPresentDimensions();
    bool resizable = topmost && engine->config->graphics.NewUi.value();
    UiTransform transform = resizable ? fullUiTransform(window) : legacyUiTransform(window);
    render->setUiTransform(transform);
    gui->layout(transform.size);
    gui->updateHover(mouse->position());
}

void updateFullScreenUiPresentation() {
    Sizei window = render->GetPresentDimensions();
    render->setUiTransform(engine->config->graphics.NewUi.value() ? fullUiTransform(window) : legacyUiTransform(window));
}
