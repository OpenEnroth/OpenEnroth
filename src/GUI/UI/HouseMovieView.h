#pragma once

#include "GUI/Widgets/Widget.h"

class GraphicsImage;

/**
 * The house movie that plays, at its natural size of 460 by 344 art pixels. Shows nothing when no house movie plays.
 */
class HouseMovieView : public Widget {
 public:
    HouseMovieView();
    virtual ~HouseMovieView() override;

    /**
     * @return                          A still of the movie for the 3D view around it, or null when no house movie
     *                                  plays, see `MPlayer::houseMovieStill()`.
     */
    [[nodiscard]] GraphicsImage *still() const;

    virtual void paint(Renderer *renderer) override;
};
