#pragma once

#include "GUI/Widgets/Button.h"

/**
 * Button whose hit area is the oval inscribed in its rectangle, the shape of a character's portrait.
 */
class OvalButton : public Button {
 public:
    /**
     * @param point                     Point in interface units.
     * @return                          Whether the point is in the oval inscribed in `hitRect()`.
     */
    [[nodiscard]] virtual bool hitTest(Pointi point) const override;
};
