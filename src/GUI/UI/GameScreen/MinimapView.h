#pragma once

#include <string>

#include "GUI/Widgets/Widget.h"

/**
 * The map of the minimap, with the party's arrow and the dots of what's around it.
 */
class MinimapView : public Widget {
 public:
    MinimapView();

    /**
     * @param point                     Point in units from the widget's top left corner. Points past the map's edges
     *                                  are on the map's scale too.
     * @return                          Hint for that point of the map.
     */
    [[nodiscard]] std::string hintAt(Pointi point) const;

    virtual void paint(Renderer *renderer) override;
};
