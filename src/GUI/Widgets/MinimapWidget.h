#pragma once

#include <optional>

#include "GUI/Toolkit/Widget.h"

#include "Library/Geometry/Point.h"

#include "PopupSource.h"

/**
 * The map of the minimap, with the party's arrow and the dots of what's around it. A right press opens a popup with the
 * hint of what's there.
 */
class MinimapWidget : public Widget, public PopupSource {
 public:
    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override;
    virtual void paint(Renderer *renderer) override;
};
