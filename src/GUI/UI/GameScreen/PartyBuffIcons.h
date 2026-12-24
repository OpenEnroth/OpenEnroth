#pragma once

#include "GUI/Widgets/Widget.h"

/**
 * The party's buff icons over the info panel, which the widget covers.
 */
class PartyBuffIcons : public Widget {
 public:
    PartyBuffIcons();

    virtual void paint(Renderer *renderer) override;
};
