#pragma once

#include <cstdint>
#include <utility>
#include <vector>

#include "Layout.h"
#include "LayoutTrack.h"

/**
 * How a child takes the width or the height of its cells.
 */
enum class CellAlignment {
    CELL_FILL, // The child gets all of it.
    CELL_START, // The child gets what it needs, on the left or at the top.
    CELL_CENTER, // The child gets what it needs, in the middle.
    CELL_END, // The child gets what it needs, on the right or at the bottom.
};
using enum CellAlignment;

/**
 * Layout that places its children in the cells of a grid. A child can span several rows and columns, and several
 * children can share a cell. A child fills its cells unless `setAlignment()` says otherwise.
 *
 * Each track, a row or a column, is as large as the largest minimum of the children that sit in it alone, and at most
 * as large as the smallest maximum of those of them that fill it. When the two disagree the minimum wins. A track that
 * no visible child sits in keeps its minimum, unless it has a stretch above zero. Such a track with no minimum and no
 * stretch takes no space and gets no spacing around it, and is how an unused row or column disappears. A child that
 * spans several tracks makes them grow when they are too small for its minimum, its maximum is not taken into account.
 *
 * How the length of the grid is split between its tracks is described at `distributeLayoutLength()`.
 */
class GridLayout : public Layout {
 public:
    [[nodiscard]] int rowCount() const {
        return _rows.size();
    }

    [[nodiscard]] int columnCount() const {
        return _columns.size();
    }

    /**
     * Adds a child in the given cells, growing the grid when they are outside it.
     *
     * @param child                     Layout to add. Must have no parent.
     * @param row                       Top row of the child, zero or more.
     * @param column                    Left column of the child, zero or more.
     * @param rowSpan                   Number of rows the child spans, one or more.
     * @param columnSpan                Number of columns the child spans, one or more.
     */
    void addChild(Layout *child, int row, int column, int rowSpan = 1, int columnSpan = 1);

    /**
     * @param child                     One of the children of this layout.
     * @param horizontal                How the child takes the width of its cells. One that doesn't fill them gets its
     *                                  minimum width.
     * @param vertical                  How the child takes the height of its cells. One that doesn't fill them gets its
     *                                  minimum height, or the one for its width if that decides, see
     *                                  `Layout::hasHeightForWidth()`.
     */
    void setAlignment(const Layout *child, CellAlignment horizontal, CellAlignment vertical);

    /**
     * @param child                     One of the children of this layout.
     * @return                          How the child takes the width and the height of its cells.
     */
    [[nodiscard]] std::pair<CellAlignment, CellAlignment> alignment(const Layout *child) const;

    /**
     * Makes the grid three rows and three columns whose outer ones stretch, so that a child of a fixed size in the
     * middle cell, at row 1 and column 1, stays in the middle of the grid.
     */
    void centerMiddleCell();

    /**
     * Sets the limits and the stretch of a row, growing the grid when the row is outside it. A track starts with no
     * limits and no stretch.
     *
     * @param row                       Row to set, zero or more.
     * @param track                     Settings for the row, in art pixels. Its minimum raises the minimum that comes
     *                                  from the children, its maximum lowers their maximum.
     */
    void setRow(int row, const LayoutTrack &track);
    void setColumn(int column, const LayoutTrack &track);

    /**
     * As `setRow()`, for the stretch only.
     */
    void setRowStretch(int row, int stretch);
    void setColumnStretch(int column, int stretch);

    /**
     * As `setRow()`, for the minimum only, in art pixels.
     */
    void setRowMinimumHeight(int row, int height);
    void setColumnMinimumWidth(int column, int width);

    /**
     * As `setRow()`, for a minimum and a maximum of the same size, in art pixels.
     */
    void setRowFixedHeight(int row, int height);
    void setColumnFixedWidth(int column, int width);

    [[nodiscard]] const LayoutTrack &row(int row) const {
        return _rows[row];
    }

    [[nodiscard]] const LayoutTrack &column(int column) const {
        return _columns[column];
    }

    /**
     * @param spacing                   Space between two neighboring rows that take space, in art pixels, zero or more.
     */
    void setRowSpacing(int spacing);
    void setColumnSpacing(int spacing);

    [[nodiscard]] virtual bool hasHeightForWidth() const override;

 protected:
    [[nodiscard]] virtual Sizes calculateSizes() const override;
    [[nodiscard]] virtual int calculateHeightForWidth(int width) const override;
    virtual void layoutChildren() override;
    virtual void childRemoved(size_t index) override;

 private:
    enum class Axis {
        AXIS_COLUMNS,
        AXIS_ROWS
    };
    using enum Axis;

    struct Cell {
        int row = 0;
        int column = 0;
        int rowSpan = 1;
        int columnSpan = 1;
        CellAlignment horizontal = CELL_FILL;
        CellAlignment vertical = CELL_FILL;
    };

    struct Tracks {
        std::vector<LayoutTrack> tracks;
        std::vector<bool> collapsed; // Whether a track takes no space and gets no spacing around it.
        int spacing = 0; // Space between two neighboring tracks that aren't collapsed.

        [[nodiscard]] int64_t totalSpacing() const;
        [[nodiscard]] int64_t sum(int LayoutTrack::*member) const;
    };

    struct Placement;

    /**
     * @param axis                      Whether to get the columns or the rows.
     * @param columns                   Placed columns when getting the rows, so that children with height for
     *                                  width report their height at the width of their cells. Null to use the
     *                                  minimum heights of the children.
     * @return                          Limits in screen pixels and stretch of every track, as they follow from the
     *                                  settings and from the visible children.
     */
    [[nodiscard]] Tracks tracks(Axis axis, const Placement *columns) const;

    /**
     * @param tracks                    Tracks to place.
     * @param start                     Position of the first track.
     * @param length                    Length to split between the tracks.
     * @return                          Position and size of every track.
     */
    [[nodiscard]] static Placement place(const Tracks &tracks, int start, int length);

 private:
    std::vector<LayoutTrack> _rows;
    std::vector<LayoutTrack> _columns;
    std::vector<Cell> _cells; // Cell of every child, in the order of `children()`.
    int _rowSpacing = 0;
    int _columnSpacing = 0;
};
