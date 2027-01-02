#include "GridLayout.h"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <functional>
#include <numeric>
#include <utility>
#include <vector>

struct GridLayout::Placement {
    std::vector<int> positions;
    std::vector<int> sizes;

    [[nodiscard]] std::pair<int, int> extent(int start, int span) const {
        int end = start + span - 1;
        return {positions[start], positions[end] + sizes[end] - positions[start]};
    }
};

static int clampedSum(int64_t sum) {
    return static_cast<int>(std::min<int64_t>(sum, MAX_LAYOUT_SIZE));
}

/**
 * @param alignment                     How a child takes the length of its cells.
 * @param free                          Length of the cells that the child leaves.
 * @return                              Where the child starts in the cells.
 */
static int alignedOffset(CellAlignment alignment, int free) {
    if (alignment == CELL_CENTER)
        return free / 2;
    return alignment == CELL_END ? free : 0;
}

/**
 * @return                              Whether that changes the tracks.
 */
static bool setTrack(std::vector<LayoutTrack> *tracks, int index, LayoutTrack track) {
    assert(index >= 0);
    assert(track.minSize >= 0 && track.minSize <= MAX_LAYOUT_SIZE && track.maxSize >= 0 && track.stretch >= 0);

    track.maxSize = std::min(track.maxSize, MAX_LAYOUT_SIZE);
    if (static_cast<size_t>(index) < tracks->size() && (*tracks)[index] == track)
        return false;
    if (tracks->size() <= static_cast<size_t>(index))
        tracks->resize(index + 1);
    (*tracks)[index] = track;
    return true;
}

/**
 * @return                              The track, or one without limits when the grid doesn't have it yet.
 */
static LayoutTrack trackAt(const std::vector<LayoutTrack> &tracks, int index) {
    return static_cast<size_t>(index) < tracks.size() ? tracks[index] : LayoutTrack();
}

void GridLayout::addChild(Layout *child, int row, int column, int rowSpan, int columnSpan) {
    assert(row >= 0 && column >= 0 && rowSpan >= 1 && columnSpan >= 1);

    if (rowCount() < row + rowSpan)
        _rows.resize(row + rowSpan);
    if (columnCount() < column + columnSpan)
        _columns.resize(column + columnSpan);

    _cells.push_back({row, column, rowSpan, columnSpan});
    appendChild(child);
}

void GridLayout::setAlignment(const Layout *child, CellAlignment horizontal, CellAlignment vertical) {
    auto pos = std::ranges::find(children(), child);
    assert(pos != children().end());

    Cell &cell = _cells[pos - children().begin()];
    if (cell.horizontal == horizontal && cell.vertical == vertical)
        return;

    cell.horizontal = horizontal;
    cell.vertical = vertical;
    invalidate();
}

std::pair<CellAlignment, CellAlignment> GridLayout::alignment(const Layout *child) const {
    auto pos = std::ranges::find(children(), child);
    assert(pos != children().end());
    const Cell &cell = _cells[pos - children().begin()];
    return {cell.horizontal, cell.vertical};
}

void GridLayout::centerMiddleCell() {
    for (int track : {0, 2}) {
        setRowStretch(track, 1);
        setColumnStretch(track, 1);
    }
}

void GridLayout::setRow(int row, const LayoutTrack &track) {
    if (setTrack(&_rows, row, track))
        invalidate();
}

void GridLayout::setColumn(int column, const LayoutTrack &track) {
    if (setTrack(&_columns, column, track))
        invalidate();
}

void GridLayout::setRowStretch(int row, int stretch) {
    LayoutTrack track = trackAt(_rows, row);
    track.stretch = stretch;
    setRow(row, track);
}

void GridLayout::setColumnStretch(int column, int stretch) {
    LayoutTrack track = trackAt(_columns, column);
    track.stretch = stretch;
    setColumn(column, track);
}

void GridLayout::setRowMinimumHeight(int row, int height) {
    LayoutTrack track = trackAt(_rows, row);
    track.minSize = height;
    setRow(row, track);
}

void GridLayout::setColumnMinimumWidth(int column, int width) {
    LayoutTrack track = trackAt(_columns, column);
    track.minSize = width;
    setColumn(column, track);
}

void GridLayout::setRowFixedHeight(int row, int height) {
    LayoutTrack track = trackAt(_rows, row);
    track.minSize = height;
    track.maxSize = height;
    setRow(row, track);
}

void GridLayout::setColumnFixedWidth(int column, int width) {
    LayoutTrack track = trackAt(_columns, column);
    track.minSize = width;
    track.maxSize = width;
    setColumn(column, track);
}

void GridLayout::setRowSpacing(int spacing) {
    assert(spacing >= 0 && spacing <= MAX_LAYOUT_SIZE);

    if (_rowSpacing == spacing)
        return;

    _rowSpacing = spacing;
    invalidate();
}

void GridLayout::setColumnSpacing(int spacing) {
    assert(spacing >= 0 && spacing <= MAX_LAYOUT_SIZE);

    if (_columnSpacing == spacing)
        return;

    _columnSpacing = spacing;
    invalidate();
}

bool GridLayout::hasHeightForWidth() const {
    return std::ranges::any_of(children(), [](Layout *child) {
        return child->isVisible() && child->hasHeightForWidth();
    });
}

Layout::Sizes GridLayout::calculateSizes() const {
    Tracks columns = tracks(AXIS_COLUMNS, nullptr);
    Tracks rows = tracks(AXIS_ROWS, nullptr);

    Sizes result;
    result.min.w = clampedSum(columns.totalSpacing() + columns.sum(&LayoutTrack::minSize));
    result.min.h = clampedSum(rows.totalSpacing() + rows.sum(&LayoutTrack::minSize));
    result.max.w = clampedSum(columns.totalSpacing() + columns.sum(&LayoutTrack::maxSize));
    result.max.h = clampedSum(rows.totalSpacing() + rows.sum(&LayoutTrack::maxSize));
    return result;
}

int GridLayout::calculateHeightForWidth(int width) const {
    Placement columns = place(tracks(AXIS_COLUMNS, nullptr), 0, width);
    Tracks rows = tracks(AXIS_ROWS, &columns);
    return clampedSum(rows.totalSpacing() + rows.sum(&LayoutTrack::minSize));
}

void GridLayout::layoutChildren() {
    Recti rect = contentRect();
    Placement columns = place(tracks(AXIS_COLUMNS, nullptr), rect.x, rect.w);
    Placement rows = place(tracks(AXIS_ROWS, &columns), rect.y, rect.h);

    for (size_t i = 0; i < children().size(); i++) {
        Layout *child = children()[i];
        if (!child->isVisible())
            continue;

        const Cell &cell = _cells[i];
        auto [x, cellW] = columns.extent(cell.column, cell.columnSpan);
        auto [y, cellH] = rows.extent(cell.row, cell.rowSpan);
        int w = cell.horizontal == CELL_FILL ? cellW : child->minSize().w;
        int h = cell.vertical == CELL_FILL ? cellH : child->hasHeightForWidth() ? child->heightForWidth(w) : child->minSize().h;
        child->layout(Recti(x + alignedOffset(cell.horizontal, cellW - w), y + alignedOffset(cell.vertical, cellH - h), w, h));
    }
}

void GridLayout::childRemoved(size_t index) {
    _cells.erase(_cells.begin() + index);
}

int64_t GridLayout::Tracks::totalSpacing() const {
    int64_t count = std::ranges::count(collapsed, false);
    return count == 0 ? 0 : (count - 1) * spacing;
}

int64_t GridLayout::Tracks::sum(int LayoutTrack::*member) const {
    return std::accumulate(tracks.begin(), tracks.end(), int64_t(0), [member](int64_t sum, const LayoutTrack &track) {
        return sum + track.*member;
    });
}

GridLayout::Tracks GridLayout::tracks(Axis axis, const Placement *columns) const {
    const std::vector<LayoutTrack> &settings = axis == AXIS_COLUMNS ? _columns : _rows;
    size_t count = settings.size();

    Tracks result;
    result.tracks = settings;
    int start = 0;
    for (LayoutTrack &track : result.tracks) { // Rounds where the tracks end, so that the rounding doesn't add up.
        int end = clampedSum(int64_t(start) + track.minSize);
        int maxEnd = clampedSum(int64_t(start) + track.maxSize);
        track.minSize = toPixels(end) - toPixels(start);
        track.maxSize = track.maxSize == MAX_LAYOUT_SIZE ? MAX_LAYOUT_SIZE : toPixels(maxEnd) - toPixels(start);
        track.step *= scale();
        start = end;
    }
    result.collapsed.assign(count, true);
    result.spacing = toPixels(axis == AXIS_COLUMNS ? _columnSpacing : _rowSpacing);

    struct Span {
        int start = 0;
        int size = 0;
        int minSize = 0;
    };
    std::vector<Span> spans;
    std::vector<int> childMax(count, MAX_LAYOUT_SIZE);
    std::vector<bool> hasSingleChild(count, false);

    for (size_t i = 0; i < children().size(); i++) {
        Layout *child = children()[i];
        if (!child->isVisible())
            continue;

        const Cell &cell = _cells[i];
        int start = axis == AXIS_COLUMNS ? cell.column : cell.row;
        int size = axis == AXIS_COLUMNS ? cell.columnSpan : cell.rowSpan;
        int minSize = axis == AXIS_COLUMNS ? child->minSize().w : child->minSize().h;
        CellAlignment alignment = axis == AXIS_COLUMNS ? cell.horizontal : cell.vertical;
        int maxSize = alignment != CELL_FILL ? MAX_LAYOUT_SIZE : axis == AXIS_COLUMNS ? child->maxSize().w : child->maxSize().h;
        if (axis == AXIS_ROWS && columns && child->hasHeightForWidth()) {
            int width = columns->extent(cell.column, cell.columnSpan).second;
            minSize = child->heightForWidth(cell.horizontal == CELL_FILL ? width : child->minSize().w);
        }

        for (int t = start; t < start + size; t++)
            result.collapsed[t] = false;

        if (size == 1) {
            result.tracks[start].minSize = std::max(result.tracks[start].minSize, minSize);
            childMax[start] = std::min(childMax[start], maxSize);
            hasSingleChild[start] = true;
        } else {
            spans.push_back({start, size, minSize});
        }
    }

    for (size_t t = 0; t < count; t++) {
        LayoutTrack &track = result.tracks[t];
        if (hasSingleChild[t]) {
            track.maxSize = std::min(track.maxSize, childMax[t]);
        } else if (result.collapsed[t] && track.stretch == 0) {
            track.maxSize = track.minSize; // A track with nothing in it doesn't grow unless it's asked to.
        }
        track.maxSize = std::max(track.maxSize, track.minSize);
        if (track.minSize > 0 || track.stretch > 0)
            result.collapsed[t] = false;
    }

    // Narrow spans first, so that a wide span sees the tracks the narrow ones have already grown.
    std::ranges::stable_sort(spans, std::less(), &Span::size);
    for (const Span &span : spans) {
        std::span<LayoutTrack> tracks(result.tracks.begin() + span.start, span.size);
        int64_t needed = int64_t(span.minSize) - int64_t(span.size - 1) * result.spacing;
        int64_t have = std::accumulate(tracks.begin(), tracks.end(), int64_t(0), [](int64_t sum, const LayoutTrack &track) {
            return sum + track.minSize;
        });
        if (needed <= have)
            continue;

        std::vector<int> sizes = distributeLayoutLength(tracks, static_cast<int>(needed));
        int64_t given = 0;
        for (size_t t = 0; t < tracks.size(); t++) {
            tracks[t].minSize = sizes[t];
            given += sizes[t];
        }

        // When the tracks can't grow that far the last one grows past its maximum.
        LayoutTrack &last = tracks.back();
        last.minSize = clampedSum(last.minSize + needed - given);
        last.maxSize = std::max(last.maxSize, last.minSize);
    }

    return result;
}

GridLayout::Placement GridLayout::place(const Tracks &tracks, int start, int length) {
    Placement result;
    result.sizes = distributeLayoutLength(tracks.tracks, clampedSum(std::max<int64_t>(0, length - tracks.totalSpacing())));
    result.positions.resize(tracks.tracks.size());

    int64_t position = start;
    bool first = true;
    for (size_t t = 0; t < tracks.tracks.size(); t++) {
        if (!tracks.collapsed[t]) {
            if (!first)
                position += tracks.spacing;
            first = false;
        }
        result.positions[t] = static_cast<int>(position);
        position += result.sizes[t];
    }
    return result;
}
