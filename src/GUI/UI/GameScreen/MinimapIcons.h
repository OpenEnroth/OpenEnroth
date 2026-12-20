#pragma once

#include "GUI/Widgets/Widget.h"

/**
 * Torchlight and Wizard Eye icons in the top corners of the minimap's frame, at the widget's top corners.
 */
class MinimapIcons : public Widget {
 public:
    MinimapIcons();

    virtual void paint() override;
};
