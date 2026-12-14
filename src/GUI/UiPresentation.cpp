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
    for (GUIWindow *window : lWindowList) { // Topmost first.
        if (window->isPressedButton())
            continue;
        gui = window->gui();
        break;
    }
    Gui::setActive(gui);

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
