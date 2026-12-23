#pragma once

#include <memory>

#include "GUI/Widgets/Widget.h"

class GraphicsImage;
class PaintingPicture;

/**
 * Bar in its slot in the picture of the full-screen loading screen, which fills up as the map loads.
 */
class PaintingLoadingBar : public Widget {
 public:
    /**
     * @param picture                   The picture, which has to outlive the bar.
     * @param image                     Image of the full bar, scaled with the picture.
     * @param progress                  How much of the bar is filled, from 0 to 1.
     */
    PaintingLoadingBar(const PaintingPicture *picture, std::shared_ptr<GraphicsImage> image, float progress);
    virtual ~PaintingLoadingBar() override;

    virtual void paint() override;

 private:
    const PaintingPicture *_picture = nullptr;
    std::shared_ptr<GraphicsImage> _image;
    float _progress = 0.0f;
};
