#include "Screen.h"

#include <cassert>
#include <memory>
#include <ranges>
#include <utility>

#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/UI/UIGameScreen.h"
#include "GUI/UI/GameScreen/GameScreenOverlay.h"
#include "GUI/UiPresentation.h"
#include "GUI/Widgets/Gui.h"

#include "Io/InputEnums.h"

void escapeTopScreen() {
    if (Screen *screen = activeScreen())
        screen->escape();
}

void ScreenDeleter::operator()(Screen *screen) const {
    screen->close();
}

Screen::~Screen() {
    assert(!_page.parent() && "Has to be closed first");
}

Screen *Screen::forPage(Widget *widget) {
    auto *page = dynamic_cast<Page *>(widget);
    return page ? page->screen() : nullptr;
}

/**
 * @param page                          Widget in the tree of `gui()`.
 * @return                              Whether a screen that fills the interface covers the widget.
 */
static bool isUnderRootPage(const Widget *page) {
    while (page->parent() != gui()->root())
        page = page->parent();
    return gui()->isCovered(page);
}

Screen::Screen() {
    gui()->updating().connect(this, [this] {
        bool isOpen = _page.parent(); // A closed screen is deleted later.
        if (isOpen && _page.isVisible() && !isUnderRootPage(&_page))
            updateWidgets();
    });
}

void Screen::showAsRootPage(std::span<const float> scales) {
    _page.setMinSize(LEGACY_SCREEN_SIZE);
    gui()->root()->addChild(&_page);
    gui()->setScale(scales, &_page);
    gui()->root()->setModal(&_page, true);
    gui()->root()->setOpaque(&_page, true);
}

void Screen::close() {
    takeOut(&_page);
    gui()->deleteLater(std::unique_ptr<SignalEndpoint>(this));
}

void Screen::takeOut(Widget *widget) {
    if (widget->parent())
        widget->parent()->removeChild(widget);
}

void Screen::takeEscape() {
    _escape.setActions({INPUT_ACTION_ESCAPE});
    _escape.activated().connect(this, &Screen::escape);
}

void Screen::Page::paint(Renderer *renderer) {
    renderer->flush2D(); // The text of the screens under this one, which would go over its pictures.
    GridPanel::paint(renderer);
    renderer->flush2D();
}

/**
 * @param predicate                     Predicate on a `const Screen *`.
 * @return                              The topmost open screen that satisfies the predicate, or null.
 */
template<class Predicate>
static Screen *findScreen(Predicate predicate) {
    for (Widget *page : gui()->root()->children() | std::views::reverse) {
        Screen *screen = Screen::forPage(page);
        if (screen && screen == gameScreen())
            for (GameScreenOverlay *overlay : gameScreen()->overlays())
                if (predicate(overlay))
                    return overlay;
        if (screen && predicate(screen))
            return screen;
    }
    return nullptr;
}

Screen *activeScreen() {
    return findScreen([](const Screen *screen) { return gui()->isLive(screen->page()); });
}

Screen *baseScreen() {
    return findScreen([](const Screen *screen) {
        const GridPanel *page = screen->page();
        return page->parent() == gui()->root() && page->isVisible() && gui()->root()->isOpaque(page);
    });
}

ScreenType currentScreenType() {
    const Screen *screen = findScreen([](const Screen *candidate) { return candidate->page()->isVisible() && candidate->screenType(); });
    return screen ? *screen->screenType() : SCREEN_VIDEO;
}
