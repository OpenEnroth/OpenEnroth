#include "LinearLayout.h"

#include <cassert>

void LinearLayout::addChild(LayoutBox *child, int stretch) {
    int index = trackCount();
    setTrack(index, {.stretch = stretch});
    if (_direction == LAYOUT_HORIZONTAL) {
        GridLayout::addChild(child, 0, index);
    } else {
        GridLayout::addChild(child, index, 0);
    }
}

void LinearLayout::addSpacing(int size) {
    setTrack(trackCount(), {.minSize = size, .maxSize = size});
}

void LinearLayout::addStretch(int stretch) {
    assert(stretch >= 1);

    setTrack(trackCount(), {.stretch = stretch});
}

void LinearLayout::setSpacing(int spacing) {
    if (_direction == LAYOUT_HORIZONTAL) {
        setColumnSpacing(spacing);
    } else {
        setRowSpacing(spacing);
    }
}

int LinearLayout::trackCount() const {
    return _direction == LAYOUT_HORIZONTAL ? columnCount() : rowCount();
}

void LinearLayout::setTrack(int index, const LayoutTrack &track) {
    if (_direction == LAYOUT_HORIZONTAL) {
        setColumn(index, track);
    } else {
        setRow(index, track);
    }
}
