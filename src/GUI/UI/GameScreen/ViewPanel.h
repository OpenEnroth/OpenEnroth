#pragma once

#include <memory>

#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/GridPanel.h"
#include "GUI/Widgets/StackPanel.h"

#include "ViewFrame.h"

class GraphicsImage;

/**
 * What a screen shows over the 3D view: a panel in the middle of it, with a border. Around the panel a larger view shows
 * the world, or a backdrop in its place, dimmed and blurred.
 */
class ViewPanel : public StackPanel {
 public:
    ViewPanel();
    virtual ~ViewPanel() override;

    /**
     * @return                          Panel in the middle, which has the size of its background, or the one set for it.
     */
    [[nodiscard]] CanvasPanel *center() {
        return &_center;
    }

    [[nodiscard]] const CanvasPanel *center() const {
        return &_center;
    }

    /**
     * @return                          Whether `center()` has a size. Without one the view stays as it is.
     */
    [[nodiscard]] bool hasCenter() const {
        return _center.artSize() != Sizei();
    }

    /**
     * @return                          Panel that fills the view under `center()`, a grid of one cell.
     */
    [[nodiscard]] GridPanel *around() {
        return &_around;
    }

    /**
     * @param style                     Border around `center()`, for art that vanilla framed with the 3D view's edges.
     *                                  It shows when the view is wide enough for it, and only its sides when the view is
     *                                  too low for the rest.
     */
    void setFrameStyle(ViewFrameStyle style) {
        _frameStyle = style;
    }

    [[nodiscard]] ViewFrameStyle frameStyle() const {
        return _frameStyle;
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
     * @param dims                      Whether the world around `center()` gets dimmed and blurred. Not when a panel
     *                                  under this one did that. A backdrop always is.
     */
    void setDimsWorld(bool dims) {
        _dimsWorld = dims;
    }

    [[nodiscard]] bool dimsWorld() const {
        return _dimsWorld;
    }

    /**
     * Fits the border, and `coversWorld()`, to the size that the view is about to get.
     *
     * @param viewSize                  Size of the 3D view, in art pixels.
     */
    void fit(Sizei viewSize);

    /**
     * @return                          Whether nothing of the world shows, because it's hidden or `center()` fills the
     *                                  view, as of the last call of `fit()`.
     */
    [[nodiscard]] bool coversWorld() const {
        return _hidesWorld || _fillsView;
    }

 protected:
    virtual void paintBackground(Renderer *renderer) override;

 private:
    ViewFrameStyle _frameStyle = VIEW_FRAME_NONE;
    std::shared_ptr<GraphicsImage> _backdrop;
    bool _hidesWorld = false;
    bool _dimsWorld = true;
    bool _fillsView = false;

    ViewFrame _frame;
    GridPanel _around;
    CanvasPanel _center;
};
