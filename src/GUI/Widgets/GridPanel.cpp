#include "GridPanel.h"

GridPanel::GridPanel() {
    setLayoutBox(&_grid);
}

GridPanel::~GridPanel() {
    detach();
}

void GridPanel::addChild(Widget *child, int row, int column, int rowSpan, int columnSpan) {
    appendChild(child);
    _grid.addChild(&child->layoutBox(), row, column, rowSpan, columnSpan);
}
