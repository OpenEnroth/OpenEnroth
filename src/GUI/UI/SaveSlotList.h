#pragma once

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/ListPanel.h"
#include "GUI/Widgets/ScrollBar.h"

#include "Library/Signals/Signal.h"
#include "Library/Geometry/Point.h"

/**
 * The slots in the save or the load menu, an item for each. Seven rows show the names of the slots from the scroll
 * position on, and a scroll bar is right of them. The panel goes over that part of the menu's art.
 *
 * An arrow key stops at the first and the last slot, repeats while it's held, and scrolls the current slot into the
 * rows. A click on a row makes its slot the current one.
 */
class SaveSlotList : public ListPanel {
 public:
    /**
     * @param idPrefix                  Ids of the rows' buttons are the prefix, `_Slot` and the row, and the one of the
     *                                  scroll bar is the prefix and `_Scroll`.
     */
    explicit SaveSlotList(std::string_view idPrefix);
    virtual ~SaveSlotList() override;

    /**
     * Replaces the slots. The first one is the current one.
     *
     * @param names                     Name of each slot.
     */
    void setNames(std::vector<std::string> names);

    /**
     * @param index                     Index of the slot.
     * @param name                      New name of the slot.
     */
    void setName(int index, std::string name);

    /**
     * @return                          Scroll bar, whose value is the scroll position, as
     *                                  `QAbstractScrollArea::verticalScrollBar()`.
     */
    [[nodiscard]] ScrollBar *scrollBar() {
        return &_scrollBar;
    }

    /**
     * @return                          Index of the slot in the top row.
     */
    [[nodiscard]] int scrollPosition() const {
        return _scrollBar.value();
    }

    /**
     * @return                          Signal of a click on a row. Its slot is the current one by then, unless the row
     *                                  is below the last slot.
     */
    [[nodiscard]] SignalView<> rowClicked() {
        return _rowClicked.view();
    }

    /**
     * @return                          Signal of a double click on a slot, which is the current one by then. The list
     *                                  can scroll between two clicks on a row, and then they're on two slots.
     */
    [[nodiscard]] SignalView<> slotDoubleClicked() {
        return _slotDoubleClicked.view();
    }

    /**
     * Scrolls the current slot into the rows, if it's out of them.
     */
    void showCurrent();

    /**
     * @return                          Top left corner of the current slot's name in the list, or none when the slot is
     *                                  scrolled out of the rows.
     */
    [[nodiscard]] std::optional<Pointi> currentNamePosition() const;

    /**
     * @param visible                   Whether the current slot shows its name. It doesn't while a text field is over
     *                                  it.
     */
    void setCurrentNameVisible(bool visible) {
        _currentNameVisible = visible;
    }

    /**
     * Shows the slots in the rows, the current one highlighted.
     */
    void updateRows();

 private:
    struct Row {
        Button button;
        Label name;
    };

    void clickRow(int row);

 private:
    std::vector<std::string> _names; // Of each slot.
    std::array<Row, 7> _rows;
    ScrollBar _scrollBar;
    bool _currentNameVisible = true;
    Signal<> _rowClicked;
    int _clickedSlot = -1; // The slot of the row that was clicked last.
    bool _isSameSlotClicked = false; // Whether the click before that was on the same slot.
    Signal<> _slotDoubleClicked;
};
