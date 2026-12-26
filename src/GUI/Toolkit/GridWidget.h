#pragma once

#include <utility>

#include "Library/Layout/GridLayout.h"

#include "ContainerWidget.h"

/**
 * Container whose children sit in the cells of a grid.
 */
class GridWidget : public ContainerWidget {
 public:
    GridWidget();
    virtual ~GridWidget() override;

    [[nodiscard]] GridLayout *grid() {
        return &_grid;
    }

    void addChild(Widget *child, int row, int column, int rowSpan = 1, int columnSpan = 1);

    /**
     * @param child                     One of `children()`.
     * @param horizontal                How it takes the width of its cells, see `GridLayout::setAlignment()`.
     * @param vertical                  How it takes the height of its cells.
     */
    void setAlignment(const Widget *child, CellAlignment horizontal, CellAlignment vertical);

    /**
     * @param child                     One of `children()`.
     * @return                          How it takes the width and the height of its cells.
     */
    [[nodiscard]] std::pair<CellAlignment, CellAlignment> alignment(const Widget *child) const;

 private:
    GridLayout _grid;
};
