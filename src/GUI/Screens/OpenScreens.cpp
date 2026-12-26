#include "OpenScreens.h"

#include <ranges>

#include "GUI/Toolkit/Gui.h"
#include "GUI/UiPresentation.h"

#include "GameScreen.h"
#include "InGameScreen.h"
#include "Screen.h"

/**
 * @param predicate                     Predicate on a `const Screen *`.
 * @return                              The topmost open screen that satisfies the predicate, or null.
 */
template<class Predicate>
static Screen *findScreen(Predicate predicate) {
    for (Widget *page : gui()->root()->children() | std::views::reverse) {
        Screen *screen = Screen::forPage(page);
        if (!screen)
            continue;
        if (screen == gameScreen())
            for (Screen *inner : gameScreen()->inGameScreens())
                if (predicate(inner))
                    return inner;
        if (predicate(screen))
            return screen;
    }
    return nullptr;
}

Screen *activeScreen() {
    return findScreen([](const Screen *screen) { return gui()->isLive(screen->page()); });
}

Screen *baseScreen() {
    return findScreen([](const Screen *screen) {
        const GridWidget *page = screen->page();
        return page->parent() == gui()->root() && page->isVisible() && gui()->root()->isOpaque(page);
    });
}

ScreenType currentScreenType() {
    const Screen *screen = findScreen([](const Screen *candidate) { return candidate->page()->isVisible() && candidate->screenType(); });
    return screen ? *screen->screenType() : SCREEN_VIDEO;
}

void escapeTopScreen() {
    if (Screen *screen = activeScreen())
        screen->escape();
}
