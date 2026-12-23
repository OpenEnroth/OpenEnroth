#pragma once

#include <vector>

#include "Io/InputEnums.h"

#include "Library/Signals/Signal.h"

#include "CanvasPanel.h"

class Button;

/**
 * Panel with a list of items that keeps a current item, as `QListView` keeps its `currentIndex()`. The arrow keys move
 * the current item, and the dialog select key, Enter by default, activates it. A held key does nothing again, unless
 * `setArrowsRepeat()` says otherwise.
 *
 * The list knows its items only as indices from 0 to `count()`, which of them are enabled, and the button of each if
 * it has one. What an item is, the widgets that show it and how the current one looks are up to whoever uses the list.
 * A list with a button for each item adds the buttons as children and names them with `setItemButton()`. The mouse then
 * makes an item the current one through its button, and a key that activates the item clicks it. A list that shows a
 * part of its items at a time, in rows that scroll, calls `setCurrentIndex()` when a row is clicked, and brings the
 * current item into view on `currentMovedByKey()`.
 *
 * The keys reach a list that has the focus, so a window gives it to its list with `setFocus()` when it opens. The mouse
 * goes through the list where it has no children.
 */
class ListPanel : public CanvasPanel {
 public:
    ListPanel();
    virtual ~ListPanel() override;

    [[nodiscard]] int count() const {
        return static_cast<int>(_enabled.size());
    }

    /**
     * Replaces the items. All of them are enabled, none has a button, and the first one is the current one.
     *
     * @param count                     How many items the list has.
     */
    void setCount(int count);

    [[nodiscard]] bool isItemEnabled(int index) const {
        return _enabled[index];
    }

    /**
     * @param index                     Index of the item.
     * @param enabled                   Whether the item can be the current one. An item that's hidden, or shown but not
     *                                  offered, can't.
     */
    void setItemEnabled(int index, bool enabled);

    /**
     * @return                          Index of the current item, or -1 when the list has none. A current item that gets
     *                                  disabled is the current one again once it's enabled, unless another one became
     *                                  the current one, and the arrow keys start from it.
     */
    [[nodiscard]] int currentIndex() const {
        return _current >= 0 && _enabled[_current] ? _current : -1;
    }

    /**
     * @param index                     Index of the item to make the current one.
     */
    void setCurrentIndex(int index);

    /**
     * @param index                     Index of the item.
     * @return                          Button that shows the item, or null when it has none.
     */
    [[nodiscard]] Button *itemButton(int index) const {
        return _buttons[index];
    }

    /**
     * @param index                     Index of the item.
     * @param button                    Button that shows the item. It has to stay until `setCount()` replaces the item.
     */
    void setItemButton(int index, Button *button);

    /**
     * @param point                     Point in interface units.
     * @return                          Index of the item whose button takes the mouse at the point, or -1, as
     *                                  `QAbstractItemView::indexAt()`.
     */
    [[nodiscard]] int indexAt(Pointi point);

    /**
     * @param follows                   Whether a press of the left mouse button makes an item current when it's on the
     *                                  item's button. It does by default.
     */
    void setCurrentFollowsPress(bool follows) {
        _currentFollowsPress = follows;
    }

    /**
     * @param follows                   Whether the mouse makes an item current when it comes over its button. It doesn't
     *                                  by default.
     */
    void setCurrentFollowsMouse(bool follows) {
        _currentFollowsMouse = follows;
    }

    /**
     * @param activates                 Whether the dialog select key activates the current item. It does by default.
     */
    void setEnterActivates(bool activates) {
        _enterActivates = activates;
    }

    /**
     * @param activates                 Whether each arrow key activates the current item, after it moved or stayed. None
     *                                  does by default.
     */
    void setArrowsActivate(bool activates) {
        _arrowsActivate = activates;
    }

    /**
     * @param repeat                    Whether an arrow key moves the current item again each time the player's system
     *                                  repeats the press, as in `QListView`. It doesn't by default.
     */
    void setArrowsRepeat(bool repeat) {
        _arrowsRepeat = repeat;
    }

    /**
     * @param wraps                     Whether up on the first item goes to the last one, and down on the last one to
     *                                  the first, as with `QCompleter::setWrapAround()`. They do by default. Otherwise
     *                                  the current item stays there, as in `QListView`.
     */
    void setWrapAround(bool wraps) {
        _wrapsAround = wraps;
    }

    /**
     * @param rows                      How many items a column has, for items that are in columns side by side, or 0 for
     *                                  items that left and right don't move between, as by default.
     */
    void setColumnRows(int rows) {
        _columnRows = rows;
    }

    /**
     * @return                          Signal of an arrow key that moved the current item, with the key's action,
     *                                  emitted at once. `setCurrentIndex()` and the mouse don't emit it.
     */
    [[nodiscard]] SignalView<InputAction> currentMovedByKey() {
        return _currentMovedByKey.view();
    }

    /**
     * @return                          Signal of a key that activated the current item, with the item's index, emitted at
     *                                  once, as `QAbstractItemView::activated()`. The click that the key makes on the
     *                                  item's button comes later, see `Button::clicked()`. The mouse doesn't emit it.
     */
    [[nodiscard]] SignalView<int> activated() {
        return _activated.view();
    }

    /**
     * Moves the current item with the arrow keys, past the disabled ones. Up and down go to the previous and the next
     * item, see `setWrapAround()` for the ends. Left and right go to the same row of the columns beside, see
     * `setColumnRows()`, and don't go past the first and the last column. The dialog select key activates the current
     * item.
     *
     * @param event                     The press.
     * @return                          Whether the key was one of the list's, see `shortcutOverrideEvent()`, and did
     *                                  something, as a repeated press may not.
     */
    virtual bool keyPressEvent(const WidgetKeyEvent &event) override;

    /**
     * Keeps the list's keys from the shortcuts. A list without items has none. Left and right are the list's only where
     * there's an item to go to or they activate the current one, and the dialog select key only if it activates.
     *
     * @param event                     The press.
     * @return                          Whether the key is one of the list's.
     */
    virtual bool shortcutOverrideEvent(const WidgetKeyEvent &event) override;

 private:
    /**
     * @param widget                    Widget to look for, or null.
     * @return                          Index of the item that has the widget as its button, or -1.
     */
    [[nodiscard]] int indexOf(const Widget *widget) const;

    [[nodiscard]] bool takesKey(const WidgetKeyEvent &event) const;

    /**
     * @param event                     The press.
     * @return                          The arrow key that the list takes, or `INPUT_ACTION_INVALID` if it's none.
     */
    [[nodiscard]] InputAction takenArrow(const WidgetKeyEvent &event) const;

    /**
     * @param arrow                     Arrow key.
     * @return                          Index of the item that the key goes to, or -1 when it goes nowhere.
     */
    [[nodiscard]] int nextIndex(InputAction arrow) const;

 private:
    std::vector<bool> _enabled; // For each item.
    std::vector<Button *> _buttons; // For each item, null where there's none.
    int _current = -1; // Can be disabled, see `currentIndex()`.
    bool _currentFollowsPress = true;
    bool _currentFollowsMouse = false;
    bool _enterActivates = true;
    bool _arrowsActivate = false;
    bool _arrowsRepeat = false;
    bool _wrapsAround = true;
    int _columnRows = 0;
    Signal<InputAction> _currentMovedByKey{this};
    Signal<int> _activated{this};
};
