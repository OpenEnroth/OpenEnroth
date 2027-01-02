#pragma once

#include <deque>
#include <memory>
#include <string>
#include <vector>

#include "Library/Color/Color.h"
#include "Library/Color/ColorTable.h"
#include "Library/Geometry/Size.h"
#include "Library/Signals/Signal.h"

#include "Button.h"
#include "CanvasWidget.h"
#include "Label.h"
#include "ListWidget.h"
#include "ScrollArea.h"
#include "TiledImageWidget.h"

/**
 * List of texts in rows of the same height that scrolls, with a scroll bar to the right of it. A click on a row makes
 * its entry the current one. An arrow key stops at the first and the last entry, repeats while it's held, and scrolls
 * the current entry into the list.
 *
 * It has widgets only for the rows that it shows, so it can have thousands of entries. A list with too few entries to
 * fill it ends in empty rows.
 */
class TextListWidget : public ListWidget {
 public:
    /**
     * @param rowIdPrefix               The id of the button of an entry is the prefix and the index of the entry.
     * @param rowCount                  How many rows the list shows.
     * @param rowSize                   Size of a row in art pixels.
     * @param rowSpacing                Space between two rows in art pixels.
     */
    TextListWidget(std::string rowIdPrefix, int rowCount, Sizei rowSize, int rowSpacing);
    virtual ~TextListWidget() override;

    void setFont(GUIFont *font);

    /**
     * @param color                     Color of the entries.
     * @param currentColor              Color of the current entry.
     */
    void setTextColors(Color color, Color currentColor);

    /**
     * @param left                      Space left of the text in a row, in art pixels.
     * @param right                     Space right of it. A longer text is cut there.
     */
    void setTextMargins(int left, int right);

    /**
     * @param image                     Image that has some rows painted in, one under the other.
     * @param rowsRect                  Where the rows are in the image, with the space under each. This part repeats
     *                                  under the entries and scrolls with them.
     */
    void setRowsImage(std::shared_ptr<GraphicsImage> image, const Recti &rowsRect);

    /**
     * Replaces the entries. The first one is the current one, and the list shows it at the top.
     *
     * @param texts                     Text of each entry.
     */
    void setTexts(std::vector<std::string> texts);

    /**
     * @return                          Scroll bar, see `ScrollArea::scrollBar()`. A step of it is a row.
     */
    [[nodiscard]] ScrollBar *scrollBar() {
        return _area.scrollBar();
    }

    /**
     * Scrolls an entry to the top of the list, or as far as the list goes, without a glide.
     *
     * @param index                     Index of the entry.
     */
    void showAtTop(int index);

    /**
     * Scrolls to where all of the current entry is shown, if there is one.
     *
     * @param motion                    How the list gets there.
     */
    void showCurrent(ScrollMotion motion);

    /**
     * @param editor                    Widget that shows the current entry in place of its text while the player edits
     *                                  it, see `setEditing()`. It has the height of the font, and it's in the list from
     *                                  now on, hidden. While it has the focus, the list leaves the keys alone.
     */
    void setEditor(Widget *editor);

    /**
     * @param editing                   Whether the editor is shown in the row of the current entry. It's hidden while
     *                                  that row is scrolled out of the list. A click on a row and another current entry
     *                                  end the editing.
     */
    void setEditing(bool editing);

    [[nodiscard]] bool isEditing() const {
        return _isEditing;
    }

    /**
     * @return                          Signal of a double click on an entry, which is the current one by then. Two
     *                                  clicks count only when both are on the same entry.
     */
    [[nodiscard]] Signal<> &entryDoubleClicked() {
        return _entryDoubleClicked;
    }

 protected:
    virtual bool keyPressEvent(const PlatformKeyEvent *event) override;
    [[nodiscard]] virtual int indexOf(const Widget *widget) const override;

 private:
    struct Row {
        int index = 0; // Of the entry that the row shows, or past the last one.
        Button button;
        Label text;
    };

    /**
     * Gives the rows the entries from the scroll position on, and puts the editor over the current one.
     */
    void updateRows();

    void clickRow(int index);

    /**
     * @param index                     Index of an entry.
     * @return                          Where the row of the entry starts in `_content`, in art pixels.
     */
    [[nodiscard]] int rowTop(int index) const {
        return index * (_rowSize.h + _rowSpacing);
    }

    /**
     * @param index                     Index of an entry.
     * @return                          Whether the list shows the row of the entry, or a part of it.
     */
    [[nodiscard]] bool isRowShown(int index);

 private:
    std::string _rowIdPrefix;
    int _rowCount = 0;
    Sizei _rowSize;
    int _rowSpacing = 0;
    GUIFont *_font = nullptr;
    Color _color = colorTable.White;
    Color _currentColor = colorTable.White;
    int _textMarginLeft = 0;
    std::vector<std::string> _texts;
    bool _isEditing = false;
    int _clickedIndex = -1; // Entry of the row that was clicked last.
    bool _isSameEntryClicked = false; // Whether the click before that was on the same entry.
    ScrollArea _area;
    CanvasWidget _content; // As tall as the rows of all entries.
    TiledImageWidget _rowsImage;
    std::deque<Row> _rows; // One more than fit, for when the list stops between two. The widgets in them can't move.
    Widget *_editor = nullptr;
    Signal<> _entryDoubleClicked;
};
