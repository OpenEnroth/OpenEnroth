#pragma once

#include "GUI/Widgets/Widget.h"

/**
 * The compass strip in its opening under the minimap's frame. It slides as the party turns.
 */
class MinimapCompass : public Widget {
 public:
    MinimapCompass();

    virtual void paint(Renderer *renderer) override;
};
