#include "Screen.h"

#include <cassert>
#include <memory>

#include "Engine/Graphics/Viewport.h"

#include "GUI/Toolkit/Gui.h"
#include "GUI/UiPresentation.h"

#include "Io/InputEnums.h"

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

Screen::~Screen() {
    assert(!_page.parent() && "Has to be closed first");
}

Screen *Screen::forPage(Widget *widget) {
    auto *page = dynamic_cast<ScreenPageWidget *>(widget);
    return page ? page->screen() : nullptr;
}

void Screen::close() {
    takeOut(&_page);
    gui()->deleteLater(std::unique_ptr<SignalEndpoint>(this));
}

void Screen::showAsRootPage(std::span<const float> scales) {
    _page.setMinSize(LEGACY_SCREEN_SIZE);
    gui()->root()->addChild(&_page);
    gui()->setScale(scales, &_page);
    gui()->root()->setModal(&_page, true);
    gui()->root()->setOpaque(&_page, true);
}

void Screen::takeEscape() {
    _escape.setActions({INPUT_ACTION_ESCAPE});
    _escape.activated().connect(this, &Screen::escape);
}

void Screen::takeOut(Widget *widget) {
    if (widget->parent())
        widget->parent()->removeChild(widget);
}
