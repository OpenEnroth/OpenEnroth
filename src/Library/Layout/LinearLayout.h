#pragma once

#include "GridLayout.h"

enum class LayoutDirection {
    LAYOUT_HORIZONTAL,
    LAYOUT_VERTICAL
};
using enum LayoutDirection;

/**
 * Grid with a single row or a single column, filled one track at a time.
 */
class LinearLayout : public GridLayout {
 public:
    explicit LinearLayout(LayoutDirection direction) : _direction(direction) {}

    [[nodiscard]] LayoutDirection direction() const {
        return _direction;
    }

    /**
     * Adds a child in a new track at the end.
     *
     * @param child                     Box to add. Must have no parent.
     * @param stretch                   Stretch of the new track, zero or more.
     */
    void addChild(LayoutBox *child, int stretch = 0);

    /**
     * Adds an empty track of the given size at the end.
     *
     * @param size                      Size of the track, zero or more.
     */
    void addSpacing(int size);

    /**
     * Adds an empty track that takes the space no other track takes.
     *
     * @param stretch                   Stretch of the track, one or more.
     */
    void addStretch(int stretch = 1);

    /**
     * @param spacing                   Space between two neighboring tracks that take space, zero or more.
     */
    void setSpacing(int spacing);

 private:
    [[nodiscard]] int trackCount() const;
    void setTrack(int index, const LayoutTrack &track);

 private:
    LayoutDirection _direction;
};
