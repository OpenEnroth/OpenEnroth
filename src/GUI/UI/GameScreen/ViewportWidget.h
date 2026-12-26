#pragma once

#include "ViewportClickWidget.h"

/**
 * The 3D view of the game screen. `pViewport` follows its rectangle, and clicks on it go to the game.
 */
class ViewportWidget : public ViewportClickWidget {
 public:
    ViewportWidget();

    virtual void placed() override;
    virtual void paint(Renderer *renderer) override;
};
