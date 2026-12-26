#pragma once

#include <memory>

#include "Library/Layout/CanvasLayout.h"

#include "ContainerWidget.h"

class GraphicsImage;

/**
 * Container of the size of a picture, or of the size set for it, with each child at a point of it. This is for vanilla
 * art that has the places of its controls painted in.
 */
class CanvasWidget : public ContainerWidget {
 public:
    CanvasWidget();
    virtual ~CanvasWidget() override;

    /**
     * @param background                Picture drawn under the children. The container has its size, unless another one
     *                                  is set.
     */
    void setBackground(std::shared_ptr<GraphicsImage> background);

    [[nodiscard]] const std::shared_ptr<GraphicsImage> &background() const {
        return _background;
    }

    /**
     * @param child                     Widget to add after the others.
     * @param position                  Top left corner of the child in the container.
     */
    void addChild(Widget *child, Pointi position);

    /**
     * @param child                     Widget to add after the others.
     * @param rect                      Rectangle of the container that the child fills, or at least its minimum size.
     */
    void addChild(Widget *child, const Recti &rect);

    /**
     * @param child                     One of `children()`.
     * @param position                  New top left corner of the child.
     */
    void moveChild(Widget *child, Pointi position);

 protected:
    virtual void paintBackground(Renderer *renderer) override;

 private:
    std::shared_ptr<GraphicsImage> _background;
    CanvasLayout _canvas;
};
