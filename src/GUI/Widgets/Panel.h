#pragma once

#include <memory>
#include <span>
#include <vector>

#include "Library/Layout/CanvasLayout.h"
#include "Library/Layout/GridLayout.h"

#include "Widget.h"

class GraphicsImage;

/**
 * Widget with children. A panel paints itself and then its children in the order they were added, and gives input to
 * the last child under the mouse first. A child is placed by the panel's layout, which a derived class provides.
 */
class Panel : public Widget {
 public:
    Panel() = default;
    virtual ~Panel() override;

    [[nodiscard]] std::span<Widget *const> children() const {
        return _children;
    }

    /**
     * Takes a child out of the panel and its layout, without destroying it.
     *
     * @param child                     One of `children()`.
     */
    void removeChild(Widget *child);

    /**
     * @param absorbsInput              Whether a press over the panel that no child takes ends at the panel, so that
     *                                  nothing under it gets it.
     */
    void setAbsorbsInput(bool absorbsInput) {
        _absorbsInput = absorbsInput;
    }

    virtual void paint() override;
    virtual void placed() override;
    virtual void unplaced() override;
    [[nodiscard]] virtual Widget *widgetAt(Pointi point) override;
    virtual bool mousePressEvent(const WidgetMouseEvent &event) override;

 protected:
    /**
     * Draws what's under the children.
     */
    virtual void paintBackground() {}

    /**
     * Draws the visible children in the order they were added.
     */
    void paintChildren();

    /**
     * @param child                     Widget to add after the others. Its layout box has to be added to the
     *                                  panel's layout by the caller.
     */
    void appendChild(Widget *child);

 private:
    std::vector<Widget *> _children;
    bool _absorbsInput = false;
};

/**
 * Panel whose children sit in the cells of a grid.
 */
class GridPanel : public Panel {
 public:
    GridPanel();
    virtual ~GridPanel() override;

    [[nodiscard]] GridLayout &grid() {
        return _grid;
    }

    void addChild(Widget *child, int row, int column, int rowSpan = 1, int columnSpan = 1);

 private:
    GridLayout _grid;
};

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
