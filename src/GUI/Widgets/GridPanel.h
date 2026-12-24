#pragma once

#include "Library/Layout/GridLayout.h"

#include "Panel.h"

/**
 * Panel whose children sit in the cells of a grid.
 */
class GridPanel : public Panel {
 public:
    GridPanel();
    virtual ~GridPanel() override;

    [[nodiscard]] GridLayout *grid() {
        return &_grid;
    }

    void addChild(Widget *child, int row, int column, int rowSpan = 1, int columnSpan = 1);

 private:
    GridLayout _grid;
};
