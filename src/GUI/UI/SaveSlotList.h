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

/**
 * The slots in the save or the load menu, an item for each. Seven rows show the names of the slots from the scroll
 * position on, and a scroll bar is right of them. The panel is 212 by 147 units, over that part of the menu's art.
 *
 * An arrow key stops at the first and the last slot, repeats while it's held, and scrolls the current slot into the
 * rows. A click on a row makes its slot the current one. A name that's being typed gets the keys and not the list, also
 * the Enter that confirms the name, and the menu's shortcuts get them before the list.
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
    [[nodiscard]] ScrollBar &scrollBar() {
        return _scrollBar;
    }

    /**
     * @return                          Index of the slot in the top row.
     */
    [[nodiscard]] int scrollPosition() const {
        return _scrollBar.value();
    }

    /**
     * @return                          Signal of a click on a row, with the index of its slot, which is the current one
     *                                  by then, or -1 for a row below the last slot, and whether the click was the second
     *                                  one of a double click. It's emitted where the click is handled.
     */
    [[nodiscard]] SignalView<int, bool> slotClicked() {
        return _slotClicked.view();
    }

    /**
     * Shows the slots in the rows, the current one highlighted.
     *
     * @param typedName                 Name being typed for the current slot, which its row shows with a cursor instead
     *                                  of the slot's name, or none.
     */
    void updateRows(std::optional<std::string_view> typedName);

    virtual bool keyPressEvent(const WidgetKeyEvent &event) override;
    virtual bool shortcutOverrideEvent(const WidgetKeyEvent &event) override;

 private:
    struct Row {
        Button button;
        Label name;
    };

    void clickRow(int row, bool isDoubleClick);

 private:
    std::vector<std::string> _names; // Of each slot.
    std::array<Row, 7> _rows;
    ScrollBar _scrollBar;
    Signal<int, bool> _slotClicked{this};
};
