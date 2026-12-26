#pragma once

#include "GUI/Widgets/Widget.h"

/**
 * Red bar that grows across the loading box as the map loads.
 */
class LoadingBar : public Widget {
 public:
    /**
     * @param length                    Length of the bar in art pixels.
     */
    explicit LoadingBar(int length);

    virtual void paint(Renderer *renderer) override;
};
