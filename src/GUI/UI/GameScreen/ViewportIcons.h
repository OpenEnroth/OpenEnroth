#pragma once

#include "GUI/Widgets/Widget.h"

/**
 * Icons in the corners of the 3D view: Fly at the top left, Water Walk at the top right and the turn-based mode hand
 * at the bottom right.
 */
class ViewportIcons : public Widget {
 public:
    ViewportIcons();

    virtual void paint(Renderer *renderer) override;
};
