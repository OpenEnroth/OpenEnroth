#include "ListWidget.h"

#include <algorithm>
#include <cassert>
#include <optional>

#include "Gui.h"
#include "ListEntryButton.h"

ListWidget::ListWidget() {
    setBackgroundTransparentForMouseEvents(true);
}

ListWidget::~ListWidget() = default;

void ListWidget::setCount(int count) {
    int oldIndex = currentIndex();
    _enabled.assign(count, true);
    _buttons.assign(count, nullptr);
    _current = count > 0 ? 0 : -1;
    if (currentIndex() != oldIndex)
        _currentIndexChanged.emit();
}

void ListWidget::setEntryEnabled(int index, bool enabled) {
    int oldIndex = currentIndex();
    _enabled[index] = enabled;
    if (currentIndex() != oldIndex)
        _currentIndexChanged.emit();
}

void ListWidget::setCurrentIndex(int index) {
    assert(index >= -1 && index < count());
    int oldIndex = currentIndex();
    _current = index;
    if (currentIndex() != oldIndex)
        _currentIndexChanged.emit();
}

void ListWidget::setEntryButton(int index, ListEntryButton *button) {
    assert(index >= 0 && index < count() && button->isInside(this));
    _buttons[index] = button;
}

void ListWidget::setFollowMode(ListFollowMode mode) {
    if (_followMode == mode)
        return;
    assert(gui() || (mode != LIST_FOLLOWS_MOUSE && _followMode != LIST_FOLLOWS_MOUSE));
    if (_followMode == LIST_FOLLOWS_MOUSE)
        gui()->hoverChanged().disconnect(this);
    _followMode = mode;
    if (mode == LIST_FOLLOWS_MOUSE)
        gui()->hoverChanged().connect(this, &ListWidget::followHover);
}

int ListWidget::indexAt(Pointi point) {
    return indexOf(widgetAt(point));
}

bool ListWidget::keyPressEvent(const PlatformKeyEvent *event) {
    if (!takesKey(event->key))
        return false;
    std::optional<NavigationAction> arrow = takenArrow(event->key);
    if (event->isAutoRepeat && (!arrow || !_arrowsRepeat))
        return true;

    if (int next = arrow ? nextIndex(*arrow) : -1; next >= 0)
        setCurrentIndex(next);
    if (int index = currentIndex(); !arrow && index >= 0) {
        if (_buttons[index]) {
            _buttons[index]->click(); // Can destroy the list, and so can the signal.
        } else {
            _activated.emit(index);
        }
    }
    return true;
}

void ListWidget::entryPressed(const ListEntryButton *button) {
    if (int index = indexOf(button); index >= 0 && _enabled[index] && _followMode == LIST_FOLLOWS_PRESS)
        setCurrentIndex(index);
}

void ListWidget::followHover() {
    if (!gui())
        return;
    if (int index = indexOf(gui()->hoverWidget()); index >= 0 && _enabled[index])
        setCurrentIndex(index);
}

int ListWidget::indexOf(const Widget *widget) const {
    auto pos = std::ranges::find(_buttons, widget);
    return widget && pos != _buttons.end() ? static_cast<int>(pos - _buttons.begin()) : -1;
}

bool ListWidget::takesKey(PlatformKey key) const {
    if (takenArrow(key))
        return true;
    return count() > 0 && _enterActivates && gui()->keyLookup()->isNavigationKey(NAVIGATION_SELECT, key);
}

std::optional<NavigationAction> ListWidget::takenArrow(PlatformKey key) const {
    if (count() == 0)
        return std::nullopt;
    const KeyLookup *keys = gui()->keyLookup();
    for (NavigationAction arrow : {NAVIGATION_UP, NAVIGATION_DOWN})
        if (keys->isNavigationKey(arrow, key))
            return arrow;
    for (NavigationAction arrow : {NAVIGATION_LEFT, NAVIGATION_RIGHT})
        if (keys->isNavigationKey(arrow, key) && nextIndex(arrow) >= 0)
            return arrow;
    return std::nullopt;
}

int ListWidget::nextIndex(NavigationAction arrow) const {
    bool isVertical = arrow == NAVIGATION_UP || arrow == NAVIGATION_DOWN;
    if (_current < 0 && (isVertical || _columnRows > 0)) {
        bool isBackward = arrow == NAVIGATION_UP || arrow == NAVIGATION_LEFT;
        for (int i = 0; i < count(); i++)
            if (int index = isBackward ? count() - 1 - i : i; _enabled[index])
                return index;
    } else if (isVertical) {
        int step = arrow == NAVIGATION_DOWN ? 1 : -1;
        int entriesToEnd = arrow == NAVIGATION_DOWN ? count() - 1 - _current : _current;
        for (int i = 1; i <= (_wrapAround ? count() - 1 : entriesToEnd); i++)
            if (int next = (_current + i * step + count()) % count(); _enabled[next])
                return next;
    } else if (_columnRows > 0) {
        int step = arrow == NAVIGATION_RIGHT ? _columnRows : -_columnRows;
        for (int i = _current + step; i >= 0 && i < count(); i += step)
            if (_enabled[i])
                return i;
    }
    return -1;
}
