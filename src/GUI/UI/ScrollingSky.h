#pragma once

#include <memory>

#include "GUI/Widgets/Widget.h"

class GraphicsImage;

/**
 * The sky that scrolls at the top of party creation's art.
 */
class ScrollingSky : public Widget {
 public:
    ScrollingSky();
    virtual ~ScrollingSky() override;

    virtual void paint(Renderer *renderer) override;

 private:
    std::shared_ptr<GraphicsImage> _sky;
};
