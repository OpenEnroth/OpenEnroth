#pragma once

#include "GUI/Toolkit/Widget.h"

/**
 * The house movie that plays, at its natural size of 460 by 344 art pixels. Shows nothing when no house movie plays.
 */
class HouseMovieWidget : public Widget {
 public:
    HouseMovieWidget();
    virtual ~HouseMovieWidget() override;

    virtual void paint(Renderer *renderer) override;
};
