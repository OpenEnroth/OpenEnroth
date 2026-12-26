#pragma once

#include <memory>

#include "GUI/Toolkit/Widget.h"

class GraphicsImage;

/**
 * The sky that scrolls at the top of party creation's art.
 */
class ScrollingSkyWidget : public Widget {
 public:
    ScrollingSkyWidget();
    virtual ~ScrollingSkyWidget() override;

    virtual void paint(Renderer *renderer) override;

 private:
    std::shared_ptr<GraphicsImage> _sky;
};
