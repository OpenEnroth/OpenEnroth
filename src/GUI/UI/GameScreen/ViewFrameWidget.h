#pragma once

#include <memory>

#include "GUI/UI/Popups/PopupBorder.h"
#include "GUI/Widgets/Widget.h"

#include "Library/Geometry/Size.h"

/**
 * Border around a screen's panel in the middle of the 3D view, see `ViewPanelWidget::setFrameStyle()`.
 */
enum class ViewFrameStyle {
    VIEW_FRAME_NONE,
    VIEW_FRAME_STONE, // The stone border of popups, 7 art pixels thick.
    VIEW_FRAME_CHAIN, // The gold chain around Town Portal's map, 10 art pixels thick.
};
using enum ViewFrameStyle;

class GraphicsImage;

/**
 * @param style                         Border around the panel.
 * @param panelSize                     Size of a screen's panel in the middle of the 3D view, in art pixels.
 * @param view                          Widget with the size of the 3D view.
 * @return                              Whether the 3D view is wide enough for the border around the panel, false for
 *                                      no border. A view too low for it gets the border's sides, see `ViewFrameWidget`.
 */
[[nodiscard]] bool viewFrameFits(ViewFrameStyle style, Sizei panelSize, const Widget *view);

/**
 * Border around a panel in the middle of the 3D view, in one of the styles of `ViewFrameStyle`. The widget has the
 * size of the view. It draws nothing when the view isn't wide enough for the border, and only the left and right sides,
 * from the view's top to its bottom, when it's too low for the rest.
 */
class ViewFrameWidget : public Widget {
 public:
    /**
     * @param panel                     Panel that the border goes around. Without a size it gets none.
     */
    explicit ViewFrameWidget(const Widget *panel);
    virtual ~ViewFrameWidget() override;

    void setStyle(ViewFrameStyle style) {
        _style = style;
    }

    [[nodiscard]] ViewFrameStyle style() const {
        return _style;
    }

    virtual void paint(Renderer *renderer) override;

 private:
    const Widget *_panel = nullptr;
    ViewFrameStyle _style = VIEW_FRAME_NONE;
    std::unique_ptr<GraphicsImage> _chain; // The chain as it was last drawn, with `_chainEdges`.
    PopupBorderEdges _chainEdges = POPUP_BORDER_ALL;
};
