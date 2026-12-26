#pragma once

#include <optional>
#include <string>

#include "GUI/Toolkit/Widget.h"

#include "Library/Geometry/Point.h"

#include "PopupSource.h"

/**
 * The map on the map book's pages: the area's picture outdoors or its walls in a dungeon, with the party's arrow and
 * the decorations the party has seen. A right press on a building opens a popup with its hint.
 */
class MapBookWidget : public Widget, public PopupSource {
 public:
    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override;
    virtual void paint(Renderer *renderer) override;

 private:
    /**
     * @param point                     Point in window pixels.
     * @return                          Hint of the building at the point of the map, or empty.
     * @offset 0x444564
     */
    [[nodiscard]] std::string hintAt(Pointi point) const;
};
