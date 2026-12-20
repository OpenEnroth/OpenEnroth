#pragma once

#include <memory>

#include "Library/Layout/CanvasLayout.h"

#include "Panel.h"

class GraphicsImage;

/**
 * Panel of the size of a picture, with each child at a point of the picture. This is for vanilla art that has the
 * places of its controls painted in.
 */
class CanvasPanel : public Panel {
 public:
    CanvasPanel();
    virtual ~CanvasPanel() override;

    /**
     * @param background                Picture drawn under the children. The panel takes its size.
     */
    void setBackground(std::shared_ptr<GraphicsImage> background);

    [[nodiscard]] const std::shared_ptr<GraphicsImage> &background() const {
        return _background;
    }

    /**
     * Sets the size of a panel without a background.
     *
     * @param size                      Size in units.
     */
    void setSize(Sizei size);

    /**
     * @param child                     Widget to add after the others.
     * @param position                  Top left corner of the child in the panel.
     */
    void addChild(Widget *child, Pointi position);

    /**
     * @param child                     Widget to add after the others.
     * @param rect                      Rectangle of the panel that the child fills, or at least its minimum size.
     */
    void addChild(Widget *child, const Recti &rect);

    /**
     * @param child                     One of `children()`.
     * @param position                  New top left corner of the child.
     */
    void moveChild(Widget *child, Pointi position);

    /**
     * @return                          Layout of the panel, for a box placed on the picture that isn't a child.
     */
    [[nodiscard]] CanvasLayout &canvas() {
        return _canvas;
    }

 protected:
    virtual void paintBackground() override;

 private:
    std::shared_ptr<GraphicsImage> _background;
    CanvasLayout _canvas;
};
