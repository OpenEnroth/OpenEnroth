#include "GridWidget.h"

#include <utility>

GridWidget::GridWidget() {
    setLayout(&_grid);
}

GridWidget::~GridWidget() {
    detach();
}

void GridWidget::addChild(Widget *child, int row, int column, int rowSpan, int columnSpan) {
    appendChild(child);
    _grid.addChild(child->layout(), row, column, rowSpan, columnSpan);
}

void GridWidget::setAlignment(const Widget *child, CellAlignment horizontal, CellAlignment vertical) {
    _grid.setAlignment(child->layout(), horizontal, vertical);
}

std::pair<CellAlignment, CellAlignment> GridWidget::alignment(const Widget *child) const {
    return _grid.alignment(child->layout());
}
