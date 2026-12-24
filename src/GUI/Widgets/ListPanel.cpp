#include "ListPanel.h"

#include <algorithm>
#include <cassert>

#include "Io/KeyboardActionMapping.h"

#include "Gui.h"
#include "ListItemButton.h"

ListPanel::ListPanel() {
    setBackgroundTransparentForMouseEvents(true);
}

ListPanel::~ListPanel() = default;

void ListPanel::setCount(int count) {
    int oldIndex = currentIndex();
    _enabled.assign(count, true);
    _buttons.assign(count, nullptr);
    _current = count > 0 ? 0 : -1;
    if (currentIndex() != oldIndex)
        _currentIndexChanged.emit();
}

void ListPanel::setItemEnabled(int index, bool enabled) {
    int oldIndex = currentIndex();
    _enabled[index] = enabled;
    if (currentIndex() != oldIndex)
        _currentIndexChanged.emit();
}

void ListPanel::setCurrentIndex(int index) {
    assert(index >= 0 && index < count());
    int oldIndex = currentIndex();
    _current = index;
    if (currentIndex() != oldIndex)
        _currentIndexChanged.emit();
}

void ListPanel::setItemButton(int index, ListItemButton *button) {
    assert(index >= 0 && index < count() && button->parent() == this);
    _buttons[index] = button;
}

void ListPanel::setFollowMode(ListFollowMode mode) {
    if (_followMode == mode)
        return;
    assert(gui() || (mode != LIST_FOLLOWS_MOUSE && _followMode != LIST_FOLLOWS_MOUSE));
    if (_followMode == LIST_FOLLOWS_MOUSE)
        gui()->hoverChanged().disconnect(this);
    _followMode = mode;
    if (mode == LIST_FOLLOWS_MOUSE)
        gui()->hoverChanged().connect(this, &ListPanel::followHover);
}

int ListPanel::indexAt(Pointi point) {
    return indexOf(widgetAt(point));
}

bool ListPanel::keyPressEvent(const PlatformKeyEvent *event) {
    if (!takesKey(event->key))
        return false;
    InputAction arrow = takenArrow(event->key);
    if (event->isAutoRepeat && (arrow == INPUT_ACTION_INVALID || !_arrowsRepeat))
        return true;

    if (int next = arrow == INPUT_ACTION_INVALID ? -1 : nextIndex(arrow); next >= 0)
        setCurrentIndex(next);
    if (int index = currentIndex(); index >= 0 && (arrow == INPUT_ACTION_INVALID || _arrowsActivate)) {
        if (_buttons[index])
            _buttons[index]->click(); // Can destroy the list, and so can the signal.
        else
            _activated.emit(index);
    }
    return true;
}

void ListPanel::itemPressed(const ListItemButton *button) {
    if (int index = indexOf(button); index >= 0 && _enabled[index] && _followMode == LIST_FOLLOWS_PRESS)
        setCurrentIndex(index);
}

void ListPanel::followHover() {
    if (int index = indexOf(gui()->hoverWidget()); index >= 0 && _enabled[index])
        setCurrentIndex(index);
}

int ListPanel::indexOf(const Widget *widget) const {
    auto pos = std::ranges::find(_buttons, widget);
    return widget && pos != _buttons.end() ? static_cast<int>(pos - _buttons.begin()) : -1;
}

bool ListPanel::takesKey(PlatformKey key) const {
    if (takenArrow(key) != INPUT_ACTION_INVALID)
        return true;
    return count() > 0 && _enterActivates && keyboardActionMapping->isBound(INPUT_ACTION_DIALOG_PRESS, key);
}

InputAction ListPanel::takenArrow(PlatformKey key) const {
    if (count() == 0)
        return INPUT_ACTION_INVALID;
    for (InputAction arrow : {INPUT_ACTION_DIALOG_UP, INPUT_ACTION_DIALOG_DOWN})
        if (keyboardActionMapping->isBound(arrow, key))
            return arrow;
    for (InputAction arrow : {INPUT_ACTION_DIALOG_LEFT, INPUT_ACTION_DIALOG_RIGHT})
        if (keyboardActionMapping->isBound(arrow, key) && (_arrowsActivate || nextIndex(arrow) >= 0))
            return arrow;
    return INPUT_ACTION_INVALID;
}

int ListPanel::nextIndex(InputAction arrow) const {
    if (arrow == INPUT_ACTION_DIALOG_UP || arrow == INPUT_ACTION_DIALOG_DOWN) {
        int step = arrow == INPUT_ACTION_DIALOG_DOWN ? 1 : -1;
        int itemsToEnd = arrow == INPUT_ACTION_DIALOG_DOWN ? count() - 1 - _current : _current;
        for (int i = 1; i <= (_wrapAround ? count() - 1 : itemsToEnd); i++)
            if (int next = (_current + i * step + count()) % count(); _enabled[next])
                return next;
    } else if (_columnRows > 0) {
        int step = arrow == INPUT_ACTION_DIALOG_RIGHT ? _columnRows : -_columnRows;
        for (int i = _current + step; i >= 0 && i < count(); i += step)
            if (_enabled[i])
                return i;
    }
    return -1;
}
