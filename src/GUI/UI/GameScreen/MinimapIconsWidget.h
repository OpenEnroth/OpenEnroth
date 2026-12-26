#pragma once

#include "GUI/Widgets/Widget.h"

/**
 * Torchlight and Wizard Eye icons in the top corners of the right column. The widget starts at the column's top left
 * corner.
 */
class MinimapIconsWidget : public Widget {
 public:
    MinimapIconsWidget();

    virtual void paint(Renderer *renderer) override;
};
