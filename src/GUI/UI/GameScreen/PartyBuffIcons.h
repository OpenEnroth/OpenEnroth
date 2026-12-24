#pragma once

#include "GUI/Widgets/Widget.h"

class GraphicsImage;

/**
 * The party's buff icons over the info panel, which the widget covers.
 */
class PartyBuffIcons : public Widget {
 public:
    PartyBuffIcons();

    /**
     * @return                          Image of the right panel to draw. At 1.5x the buff icon outlines painted into
     *                                  it are taken out, they are redrawn at window resolution.
     */
    [[nodiscard]] static GraphicsImage *rightPanelImage();

    virtual void paint(Renderer *renderer) override;
};
