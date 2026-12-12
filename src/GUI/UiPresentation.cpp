#include "UiPresentation.h"

#include "Application/GameConfig.h"

#include "Engine/Engine.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"

#include "GUI/GUIWindow.h"
#include "GUI/Widgets/Gui.h"

/**
 * @return                              Whether the window only shows a pressed button for a moment, over whatever
 *                                      screen is under it.
 */
static bool isPressedButtonWindow(WindowType type) {
    switch (type) {
    case WINDOW_PRESSED_BUTTON:
    case WINDOW_CHARACTERS_PRESSED_BUTTON:
    case WINDOW_PRESSED_BUTTON_TRANSPARENT:
    case WINDOW_SAVE_LOAD_BUTTON:
    case WINDOW_LOAD_GAME_CANCEL_BUTTON:
    case WINDOW_GENERIC_CANCEL:
    case WINDOW_EXIT_CHARACTER_WINDOW:
    case WINDOW_BOOKS_BUTTON_OVERLAY:
        return true;
    default:
        return false;
    }
}

void updateUiPresentation() {
    Gui *gui = nullptr;
    if (engine->config->graphics.NewUi.value()) {
        for (GUIWindow *window : lWindowList) { // Topmost first.
            if (window->isPressedButton() || isPressedButtonWindow(window->eWindowType))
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
