#pragma once

#include "GUI/Toolkit/Widget.h"

/**
 * The 3D view of the game screen. `pViewport` follows its rectangle, and the weather is drawn over the world. It leaves
 * the mouse to a `ViewportClickWidget`.
 */
class ViewportWidget : public Widget {
 public:
    ViewportWidget();

    virtual void placed() override;
    virtual void paint(Renderer *renderer) override;
};
