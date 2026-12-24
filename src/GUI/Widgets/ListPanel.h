#pragma once

#include <vector>

#include "Io/InputEnums.h"

#include "Library/Signals/Signal.h"

#include "CanvasPanel.h"

class ListItemButton;

/**
 * What makes an item of a `ListPanel` the current one, besides the arrow keys.
 */
enum class ListFollowMode {
    LIST_FOLLOWS_NOTHING,
    LIST_FOLLOWS_PRESS,         // A press of the left mouse button on the item's button.
    LIST_FOLLOWS_MOUSE,         // The mouse coming over the item's button.
};
using enum ListFollowMode;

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
 * current item into view on `currentIndexChanged()`.
 *
 * The keys reach a list that has the focus, so a screen gives it to its list with `setFocus()` when it opens. The mouse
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
     * @return                          Signal for each change of `currentIndex()`.
     */
    [[nodiscard]] SignalView<> currentIndexChanged() {
        return _currentIndexChanged.view();
    }

    /**
     * @param index                     Index of the item.
     * @return                          Button that shows the item, or null when it has none.
     */
    [[nodiscard]] ListItemButton *itemButton(int index) const {
        return _buttons[index];
    }

    /**
     * @param index                     Index of the item.
     * @param button                    Button that shows the item, one of `children()`. It has to stay until
     *                                  `setCount()` replaces the item.
     */
    void setItemButton(int index, ListItemButton *button);

    /**
     * @param point                     Point in interface units.
     * @return                          Index of the item whose button takes the mouse at the point, or -1, as
     *                                  `QAbstractItemView::indexAt()`.
     */
    [[nodiscard]] int indexAt(Pointi point);

    /**
     * @param mode                      What makes an enabled item the current one, a press by default. A list that
     *                                  follows the mouse has to be in the tree of a `Gui`.
     */
    void setFollowMode(ListFollowMode mode);

    [[nodiscard]] ListFollowMode followMode() const {
        return _followMode;
    }

    /**
     * @param activates                 Whether the dialog select key activates the current item. It does by default.
     */
    void setEnterActivates(bool activates) {
        _enterActivates = activates;
    }

    [[nodiscard]] bool enterActivates() const {
        return _enterActivates;
    }

    /**
     * @param activates                 Whether each arrow key activates the current item, after it moved or stayed. None
     *                                  does by default.
     */
    void setArrowsActivate(bool activates) {
        _arrowsActivate = activates;
    }

    [[nodiscard]] bool arrowsActivate() const {
        return _arrowsActivate;
    }

    /**
     * @param repeat                    Whether an arrow key moves the current item again while it's held, as in
     *                                  `QListView`. It doesn't by default.
     */
    void setArrowsRepeat(bool repeat) {
        _arrowsRepeat = repeat;
    }

    [[nodiscard]] bool arrowsRepeat() const {
        return _arrowsRepeat;
    }

    /**
     * @param wraps                     Whether up on the first item goes to the last one, and down on the last one to
     *                                  the first, as with `QCompleter::setWrapAround()`. They do by default. Otherwise
     *                                  the current item stays there, as in `QListView`.
     */
    void setWrapAround(bool wraps) {
        _wrapAround = wraps;
    }

    [[nodiscard]] bool wrapAround() const {
        return _wrapAround;
    }

    /**
     * @param rows                      How many items a column has, for items that are in columns side by side, or 0 for
     *                                  items that left and right don't move between, as by default.
     */
    void setColumnRows(int rows) {
        _columnRows = rows;
    }

    [[nodiscard]] int columnRows() const {
        return _columnRows;
    }

    /**
     * @return                          Signal of a key that activated the current item, with the item's index, as
     *                                  `QAbstractItemView::activated()`. For an item with a button, the button clicks
     *                                  instead. The mouse doesn't emit it.
     */
    [[nodiscard]] SignalView<int> activated() {
        return _activated.view();
    }

 protected:
    /**
     * Moves the current item with the arrow keys, past the disabled ones. Up and down go to the previous and the next
     * item, see `setWrapAround()` for the ends. Left and right go to the same row of the columns beside, see
     * `setColumnRows()`, and don't go past the first and the last column. The dialog select key activates the current
     * item.
     *
     * A list without items uses no keys. Left and right are the list's only where there's an item to go to or they
     * activate the current one, and the dialog select key only if it activates.
     *
     * @param event                     The press.
     * @return                          Whether the key is one of the list's, also when a repeated press does nothing.
     */
    virtual bool keyPressEvent(const PlatformKeyEvent *event) override;

 private:
    friend class ListItemButton;

    void itemPressed(const ListItemButton *button);

    /**
     * Makes the item under the mouse the current one, if it's enabled.
     */
    void followHover();

    /**
     * @param widget                    Widget to look for, or null.
     * @return                          Index of the item that has the widget as its button, or -1.
     */
    [[nodiscard]] int indexOf(const Widget *widget) const;

    [[nodiscard]] bool takesKey(PlatformKey key) const;

    /**
     * @param key                       Key that is pressed.
     * @return                          The arrow key that the list takes, or `INPUT_ACTION_INVALID` if it's none.
     */
    [[nodiscard]] InputAction takenArrow(PlatformKey key) const;

    /**
     * @param arrow                     Arrow key.
     * @return                          Index of the item that the key goes to, or -1 when it goes nowhere.
     */
    [[nodiscard]] int nextIndex(InputAction arrow) const;

 private:
    std::vector<bool> _enabled; // For each item.
    std::vector<ListItemButton *> _buttons; // For each item, null where there's none.
    int _current = -1; // Can be disabled, see `currentIndex()`.
    ListFollowMode _followMode = LIST_FOLLOWS_PRESS;
    bool _enterActivates = true;
    bool _arrowsActivate = false;
    bool _arrowsRepeat = false;
    bool _wrapAround = true;
    int _columnRows = 0;
    Signal<> _currentIndexChanged{this};
    Signal<int> _activated{this};
};
