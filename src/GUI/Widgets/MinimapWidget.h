#pragma once

#include <string>

#include "GUI/Toolkit/Widget.h"

#include "Library/Geometry/Point.h"

/**
 * The map of the minimap, with the party's arrow and the dots of what's around it.
 */
class MinimapWidget : public Widget {
 public:
    MinimapWidget();

    /**
     * @param point                     Point in window pixels. Points past the map's edges are on the map's scale too.
     * @return                          Hint for that point of the map.
     */
    [[nodiscard]] std::string hintAt(Pointi point) const;

    virtual void paint(Renderer *renderer) override;
};
