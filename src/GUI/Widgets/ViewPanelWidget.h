#pragma once

#include <memory>

#include "GUI/Toolkit/CanvasWidget.h"
#include "GUI/Toolkit/GridWidget.h"
#include "GUI/Toolkit/StackWidget.h"

#include "Library/Geometry/Size.h"

#include "ViewFrameWidget.h"

class GraphicsImage;

/**
 * What a screen shows over the 3D view: a panel in the middle of it, with a border. Around the panel a larger view
 * shows the world, or a backdrop in its place, dimmed and blurred.
 */
class ViewPanelWidget : public StackWidget {
 public:
    ViewPanelWidget();
    virtual ~ViewPanelWidget() override;

    /**
     * @return                          Panel in the middle, which has the size of its background, or the one set for
     *                                  it.
     */
    [[nodiscard]] CanvasWidget *center() {
        return &_center;
    }

    [[nodiscard]] const CanvasWidget *center() const {
        return &_center;
    }

    /**
     * @return                          Whether `center()` has a size. Without one the view stays as it is.
     */
    [[nodiscard]] bool hasCenter() const {
        return _center.artSize() != Sizei();
    }

    /**
     * @return                          Grid of one cell that fills the view under `center()`.
     */
    [[nodiscard]] GridWidget *around() {
        return &_around;
    }

    /**
     * @param style                     Border around `center()`, for art that vanilla framed with the 3D view's edges.
     *                                  It shows when the view is wide enough for it, and only its sides when the view
     *                                  is too low for the rest.
     */
    void setFrameStyle(ViewFrameStyle style) {
        _frame.setStyle(style);
    }

    [[nodiscard]] ViewFrameStyle frameStyle() const {
        return _frame.style();
    }

    /**
     * @param hides                     Whether `backdrop()` shows around `center()` instead of the world, or black
     *                                  without one.
     */
    void setHidesWorld(bool hides) {
        _hidesWorld = hides;
    }

    [[nodiscard]] bool hidesWorld() const {
        return _hidesWorld;
    }

    /**
     * @param backdrop                  Picture that fills the view when the world is hidden, or null.
     */
    void setBackdrop(std::shared_ptr<GraphicsImage> backdrop);

    [[nodiscard]] const std::shared_ptr<GraphicsImage> &backdrop() const {
        return _backdrop;
    }

    /**
     * @param dims                      Whether to dim and blur the world around `center()`. False when a panel under
     *                                  this one already does. A backdrop is dimmed and blurred either way.
     */
    void setDimsWorld(bool dims) {
        _dimsWorld = dims;
    }

    [[nodiscard]] bool dimsWorld() const {
        return _dimsWorld;
    }

    /**
     * @param viewSize                  Size of the 3D view in window pixels.
     * @return                          Whether nothing of the world shows in it, because it's hidden or `center()`
     *                                  fills the view.
     */
    [[nodiscard]] bool coversWorld(Sizei viewSize) const {
        return _hidesWorld || fillsView(viewSize);
    }

 protected:
    virtual void paintBackground(Renderer *renderer) override;

 private:
    [[nodiscard]] bool fillsView(Sizei viewSize) const;

 private:
    std::shared_ptr<GraphicsImage> _backdrop;
    bool _hidesWorld = false;
    bool _dimsWorld = true;

    CanvasWidget _center;
    ViewFrameWidget _frame{&_center};
    GridWidget _around;
};
