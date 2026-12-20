#pragma once

#include "GUI/Widgets/Button.h"

/**
 * Button whose hit area is the oval inscribed in its rectangle, the shape of a character's portrait.
 */
class OvalButton : public Button {
 public:
    [[nodiscard]] virtual Widget *widgetAt(Pointi point) override;
};
