#pragma once

#include <optional>

#include "GUI/Toolkit/Widget.h"

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Rect.h"

#include "PopupSource.h"

/**
 * The map of the minimap, with the party's arrow and the dots of what's around it. Its margins are where the frame goes
 * around the map. A right press opens a popup with the hint of what's there, on the margins too.
 */
class MinimapWidget : public Widget, public PopupSource {
 public:
    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override;
    virtual void paint(Renderer *renderer) override;

 private:
    /**
     * @return                          Rectangle of the map in window pixels.
     */
    [[nodiscard]] Recti mapRect() const;
};
