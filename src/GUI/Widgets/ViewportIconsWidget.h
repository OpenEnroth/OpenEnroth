#pragma once

#include "GUI/Toolkit/Widget.h"

/**
 * Icons in the corners of the 3D view: Fly at the top left, Water Walk at the top right and the turn-based mode hand
 * at the bottom right.
 */
class ViewportIconsWidget : public Widget {
 public:
    ViewportIconsWidget();

    virtual void paint(Renderer *renderer) override;
};
