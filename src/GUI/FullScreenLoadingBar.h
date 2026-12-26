#pragma once

#include <memory>

#include "GUI/Widgets/Widget.h"

class GraphicsImage;
class FullScreenImageWidget;

/**
 * Bar in its slot in the picture of the full-screen loading screen, which fills up as the map loads.
 */
class FullScreenLoadingBar : public Widget {
 public:
    /**
     * @param picture                   The picture, which has to outlive the bar.
     * @param image                     Image of the full bar, scaled with the picture.
     * @param progress                  How much of the bar is filled, from 0 to 1.
     */
    FullScreenLoadingBar(const FullScreenImageWidget *picture, std::shared_ptr<GraphicsImage> image, float progress);
    virtual ~FullScreenLoadingBar() override;

    virtual void paint(Renderer *renderer) override;

 private:
    const FullScreenImageWidget *_picture = nullptr;
    std::shared_ptr<GraphicsImage> _image;
    float _progress = 0.0f;
};
