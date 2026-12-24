#pragma once

#include <cstdint>
#include <vector>

#include "LayoutBox.h"
#include "LayoutTrack.h"

/**
 * Layout that places its children in the cells of a grid. A child can span several rows and columns, and several
 * children can share a cell. A child always fills its cells.
 *
 * Each track, a row or a column, is as large as the largest minimum of the children that sit in it alone, and at most
 * as large as the smallest maximum of those children. When the two disagree the minimum wins. A track that no visible
 * child sits in keeps its minimum, unless it has a stretch above zero. Such a track with no minimum and no stretch
 * takes no space and gets no spacing around it, and is how an unused row or column disappears. A child that spans
 * several tracks makes them grow when they are too small for its minimum, its maximum is not taken into account.
 *
 * How the length of the grid is split between its tracks is described at `distributeLayoutLength()`.
 */
class GridLayout : public LayoutBox {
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
     * @param child                     Box to add. Must have no parent.
     * @param row                       Top row of the child, zero or more.
     * @param column                    Left column of the child, zero or more.
     * @param rowSpan                   Number of rows the child spans, one or more.
     * @param columnSpan                Number of columns the child spans, one or more.
     */
    void addChild(LayoutBox *child, int row, int column, int rowSpan = 1, int columnSpan = 1);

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

    [[nodiscard]] int rowSpacing() const {
        return _rowSpacing;
    }

    [[nodiscard]] int columnSpacing() const {
        return _columnSpacing;
    }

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
