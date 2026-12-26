#pragma once

#include <optional>

#include "GUI/UI/Popups/PopupSource.h"
#include "GUI/Widgets/Widget.h"

#include "Library/Geometry/Point.h"

/**
 * The party's buff icons over the info panel, which the widget covers. A right press on their area opens the popup with
 * the party's spells.
 */
class PartyBuffsWidget : public Widget, public PopupSource {
 public:
    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override;
    [[nodiscard]] virtual bool hitTest(Pointi point) const override;
    virtual void paint(Renderer *renderer) override;
};
