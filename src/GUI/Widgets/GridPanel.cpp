#include "GridPanel.h"

#include <utility>

GridPanel::GridPanel() {
    setLayoutBox(&_grid);
}

GridPanel::~GridPanel() {
    detach();
}

void GridPanel::addChild(Widget *child, int row, int column, int rowSpan, int columnSpan) {
    appendChild(child);
    _grid.addChild(child->layoutBox(), row, column, rowSpan, columnSpan);
}

void GridPanel::setAlignment(const Widget *child, CellAlignment horizontal, CellAlignment vertical) {
    _grid.setAlignment(child->layoutBox(), horizontal, vertical);
}

std::pair<CellAlignment, CellAlignment> GridPanel::alignment(const Widget *child) const {
    return _grid.alignment(child->layoutBox());
}
