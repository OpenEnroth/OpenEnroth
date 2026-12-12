#include "UiPresentation.h"

#include "Application/GameConfig.h"

#include "Engine/Engine.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"

#include "GUI/GUIWindow.h"
#include "GUI/Widgets/Gui.h"

void updateUiPresentation() {
    Gui *gui = nullptr;
    if (engine->config->graphics.NewUi.value()) {
        for (GUIWindow *window : lWindowList) { // Topmost first.
            if (window->isPressedButton())
                continue;
            gui = window->gui();
            break;
        }
    }
    Gui::setActive(gui);

    if (!gui) {
        pViewport = LEGACY_VIEWPORT;
        return;
    }

    UiTransform transform = fullUiTransform(render->GetPresentDimensions());
    render->setUiTransform(transform);
    gui->layout(transform.size);
}
