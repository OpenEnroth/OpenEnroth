#include "ListPanel.h"

#include <algorithm>
#include <cassert>

#include "Button.h"

ListPanel::ListPanel() {
    setBackgroundTransparentForMouseEvents(true);
}

ListPanel::~ListPanel() = default;

void ListPanel::setCount(int count) {
    _enabled.assign(count, true);
    _buttons.assign(count, nullptr);
    _current = count > 0 ? 0 : -1;
}

void ListPanel::setItemEnabled(int index, bool enabled) {
    _enabled[index] = enabled;
}

void ListPanel::setCurrentIndex(int index) {
    assert(index >= 0 && index < count());
    _current = index;
}

void ListPanel::setItemButton(int index, Button *button) {
    assert(index >= 0 && index < count());
    _buttons[index] = button;
    button->mousePressed().connect(this, [this, button] {
        if (int index = indexOf(button); index >= 0 && _enabled[index] && _currentFollowsPress)
            setCurrentIndex(index);
    });
    button->hovered().connect(this, [this, button] {
        if (int index = indexOf(button); index >= 0 && _enabled[index] && _currentFollowsMouse)
            setCurrentIndex(index);
    });
}

int ListPanel::indexAt(Pointi point) {
    return indexOf(widgetAt(point));
}

bool ListPanel::keyPressEvent(const WidgetKeyEvent &event) {
    if (!takesKey(event))
        return false;
    InputAction arrow = takenArrow(event);
    if (event.isAutoRepeat && (arrow == INPUT_ACTION_INVALID || !_arrowsRepeat))
        return false;

    if (int next = arrow == INPUT_ACTION_INVALID ? -1 : nextIndex(arrow); next >= 0) {
        _current = next;
        _currentMovedByKey.emit(arrow);
    }
    if (int index = currentIndex(); index >= 0 && (arrow == INPUT_ACTION_INVALID || _arrowsActivate)) {
        if (_buttons[index])
            _buttons[index]->click();
        _activated.emit(index);
    }
    return true;
}

bool ListPanel::shortcutOverrideEvent(const WidgetKeyEvent &event) {
    return takesKey(event);
}

int ListPanel::indexOf(const Widget *widget) const {
    auto pos = std::ranges::find(_buttons, widget);
    return widget && pos != _buttons.end() ? static_cast<int>(pos - _buttons.begin()) : -1;
}

bool ListPanel::takesKey(const WidgetKeyEvent &event) const {
    if (takenArrow(event) != INPUT_ACTION_INVALID)
        return true;
    return count() > 0 && _enterActivates && event.matches(INPUT_ACTION_DIALOG_PRESS);
}

InputAction ListPanel::takenArrow(const WidgetKeyEvent &event) const {
    if (count() == 0)
        return INPUT_ACTION_INVALID;
    for (InputAction arrow : {INPUT_ACTION_DIALOG_UP, INPUT_ACTION_DIALOG_DOWN})
        if (event.matches(arrow))
            return arrow;
    for (InputAction arrow : {INPUT_ACTION_DIALOG_LEFT, INPUT_ACTION_DIALOG_RIGHT})
        if (event.matches(arrow) && (_arrowsActivate || nextIndex(arrow) >= 0))
            return arrow;
    return INPUT_ACTION_INVALID;
}

int ListPanel::nextIndex(InputAction arrow) const {
    if (arrow == INPUT_ACTION_DIALOG_UP || arrow == INPUT_ACTION_DIALOG_DOWN) {
        int step = arrow == INPUT_ACTION_DIALOG_DOWN ? 1 : -1;
        int itemsToEnd = arrow == INPUT_ACTION_DIALOG_DOWN ? count() - 1 - _current : _current;
        for (int i = 1; i <= (_wrapsAround ? count() - 1 : itemsToEnd); i++)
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
