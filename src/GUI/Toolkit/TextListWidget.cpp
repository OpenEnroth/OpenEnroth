#include "TextListWidget.h"

#include <algorithm>
#include <cassert>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "GUI/GUIFont.h"

TextListWidget::TextListWidget(std::string rowIdPrefix, int rowCount, Sizei rowSize, int rowSpacing) :
    _rowIdPrefix(std::move(rowIdPrefix)), _rowCount(rowCount), _rowSize(rowSize), _rowSpacing(rowSpacing) {
    setArrowsRepeat(true);
    setWrapAround(false);
    currentIndexChanged().connect(this, [this] {
        _isEditing = false;
        showCurrent(SCROLL_GLIDE);
        updateRows();
    });

    _area.setWidget(&_content);
    _area.setLineStep(_rowSize.h, _rowSpacing);
    _area.setFixedSize({_rowSize.w, rowTop(_rowCount) - _rowSpacing});
    addChild(&_area, 0, 0);
    addChild(scrollBar(), 0, 1);
    setAlignment(scrollBar(), CELL_START, CELL_CENTER);
    scrollBar()->valueChanged().connect(this, &TextListWidget::updateRows);

    _content.addChild(&_rowsImage, {0, 0});
    for (int i = 0; i <= _rowCount; i++) {
        Row &row = _rows.emplace_back();
        row.button.setFixedSize(_rowSize);
        row.button.clicked().connect(this, [this, &row] { clickRow(row.index); });
        row.button.doubleClicked().connect(this, [this] {
            if (_isSameEntryClicked)
                _entryDoubleClicked.emit();
        });
        _content.addChild(&row.button, {0, 0});
        row.text.setTruncated(true);
        _content.addChild(&row.text, {0, 0});
    }
    setTexts({});
}

TextListWidget::~TextListWidget() = default;

void TextListWidget::setFont(GUIFont *font) {
    _font = font;
    for (Row &row : _rows)
        row.text.setFont(font);
    updateRows();
}

void TextListWidget::setTextColors(Color color, Color currentColor) {
    _color = color;
    _currentColor = currentColor;
    updateRows();
}

void TextListWidget::setTextMargins(int left, int right) {
    _textMarginLeft = left;
    for (Row &row : _rows)
        row.text.setFixedWidth(_rowSize.w - left - right);
    updateRows();
}

void TextListWidget::setRowsImage(std::shared_ptr<GraphicsImage> image, const Recti &rowsRect) {
    assert(rowsRect.h % rowTop(1) == 0);
    _rowsImage.setImage(std::move(image), rowsRect);
    _rowsImage.setFixedSize({_rowSize.w, rowTop(_rowCount + 1) + rowsRect.h}); // The image starts up to one repeat above the first row shown.
    updateRows();
}

void TextListWidget::setTexts(std::vector<std::string> texts) {
    _texts = std::move(texts);
    setCount(std::ssize(_texts));
    _content.setFixedSize({_rowSize.w, rowTop(std::max(count(), _rowCount)) - _rowSpacing});
    _isEditing = false;
    _clickedIndex = -1; // A click on an old entry and one on a new one aren't a double click.
    showAtTop(0);
    updateRows();
}

void TextListWidget::showAtTop(int index) {
    _area.showAtTop(rowTop(index));
}

void TextListWidget::showCurrent(ScrollMotion motion) {
    if (currentIndex() != -1)
        _area.ensureVisible(rowTop(currentIndex()), _rowSize.h, motion);
}

void TextListWidget::setEditor(Widget *editor) {
    assert(!_editor);
    _editor = editor;
    _editor->setVisible(false);
    _content.addChild(_editor, {0, 0});
}

void TextListWidget::setEditing(bool editing) {
    assert(_editor);
    _isEditing = editing;
    updateRows();
}

bool TextListWidget::keyPressEvent(const PlatformKeyEvent *event) {
    if (_editor && _editor->isFocused())
        return false;
    return ListWidget::keyPressEvent(event);
}

int TextListWidget::indexOf(const Widget *widget) const {
    for (const Row &row : _rows)
        if (widget == &row.button && row.index < count())
            return row.index;
    return -1;
}

void TextListWidget::updateRows() {
    bool isEditorShown = _isEditing && currentIndex() != -1 && isRowShown(currentIndex());
    int textTop = _font ? (_rowSize.h - _font->GetHeight()) / 2 : 0;
    int firstIndex = scrollBar()->value() / (rowTop(1) * SCROLL_UNITS_PER_PIXEL);

    for (int index = firstIndex; index < firstIndex + std::ssize(_rows); index++) {
        Row &row = _rows[index % _rows.size()]; // An entry keeps its row while it's shown, or two clicks on it wouldn't be a double click.
        row.index = index;
        bool isCurrent = row.index == currentIndex();
        bool isShown = row.index < std::max(count(), _rowCount) && isRowShown(row.index);
        row.button.setId(_rowIdPrefix + std::to_string(row.index));
        row.button.setVisible(isShown);
        row.text.setVisible(isShown);
        row.text.setColor(isCurrent ? _currentColor : _color);
        row.text.setText(row.index < count() && !(isCurrent && isEditorShown) ? _texts[row.index] : std::string());
        _content.moveChild(&row.button, {0, rowTop(row.index)});
        _content.moveChild(&row.text, {_textMarginLeft, rowTop(row.index) + textTop});
    }
    if (_rowsImage.image()) {
        int top = rowTop(firstIndex);
        _content.moveChild(&_rowsImage, {0, top - top % _rowsImage.tile().h});
    }
    if (_editor) {
        if (isEditorShown)
            _content.moveChild(_editor, {_textMarginLeft, rowTop(currentIndex()) + textTop});
        _editor->setVisible(isEditorShown);
    }
}

void TextListWidget::clickRow(int index) {
    bool isEntry = index < count() && isEntryEnabled(index);
    _isSameEntryClicked = index == _clickedIndex && isEntry;
    _clickedIndex = index;
    if (isEntry) {
        setCurrentIndex(index);
        showCurrent(SCROLL_GLIDE); // It could have been the current one already.
    }
    if (_isEditing)
        setEditing(false);
}

bool TextListWidget::isRowShown(int index) {
    int top = rowTop(index) * SCROLL_UNITS_PER_PIXEL - scrollBar()->value();
    return top < (rowTop(_rowCount) - _rowSpacing) * SCROLL_UNITS_PER_PIXEL && top > -_rowSize.h * SCROLL_UNITS_PER_PIXEL;
}
