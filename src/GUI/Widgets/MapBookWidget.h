#pragma once

#include <string>

#include "GUI/Toolkit/Widget.h"

#include "Library/Geometry/Point.h"

/**
 * The map on the map book's pages: the area's picture outdoors or its walls in a dungeon, with the party's arrow and
 * the decorations the party has seen.
 */
class MapBookWidget : public Widget {
 public:
    MapBookWidget();

    /**
     * @param point                     Point in window pixels. Points past the map's edges are on the map's scale too.
     * @return                          Hint of the building at the point of the map, or empty.
     * @offset 0x444564
     */
    [[nodiscard]] std::string hintAt(Pointi point) const;

    virtual void paint(Renderer *renderer) override;
};
