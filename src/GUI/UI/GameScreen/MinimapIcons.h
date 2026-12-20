#pragma once

#include "GUI/Widgets/Widget.h"

/**
 * Torchlight and Wizard Eye icons in the top corners of the minimap's frame, at the widget's top corners.
 */
class MinimapIcons : public Widget {
 public:
    MinimapIcons();

    /**
     * Draws the icons for a minimap panel that isn't the widget's, like the top of a right column that a window covers.
     *
     * @param panelOrigin               Top left corner of the minimap panel. Torchlight is drawn there and wizard eye
     *                                  138 units to the right.
     */
    static void paintAt(Pointi panelOrigin);

    virtual void paint() override;
};
