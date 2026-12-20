#pragma once

#include "GUI/UI/PopupBorder.h"
#include "GUI/Widgets/ComposedPicture.h"

#include "Library/Geometry/Size.h"

/**
 * Border around a window's panel in the middle of the 3D view, see `GameScreenOverlay::setViewFrame()`.
 */
enum class ViewFrameStyle {
    VIEW_FRAME_NONE,
    VIEW_FRAME_STONE, // The stone border of popups, 7 units thick.
    VIEW_FRAME_CHAIN, // The gold chain around Town Portal's map, 10 units thick.
};
using enum ViewFrameStyle;

/**
 * @param style                         Border around the panel.
 * @param panelSize                     Size of a window's panel in the middle of the 3D view.
 * @param viewSize                      Size of the 3D view.
 * @return                              Whether the 3D view is wide enough for the border around the panel, false for
 *                                      no border. A view too low for it gets the border's sides, see
 *                                      `GameScreenOverlay::setViewFrame()`.
 */
[[nodiscard]] bool viewFrameFits(ViewFrameStyle style, Sizei panelSize, Sizei viewSize);

/**
 * @param style                         Border around a window's panel.
 * @return                              The border's thickness on every side, in units.
 */
[[nodiscard]] int viewFrameWidth(ViewFrameStyle style);

/**
 * Border around a window's panel in the 3D view, in one of the styles of `ViewFrameStyle`, grown to the widget's size.
 * The edges say whether it has all four sides or only the left and the right one.
 */
class ViewFrame : public ComposedPicture {
 public:
    ViewFrame();
    virtual ~ViewFrame() override;

    void setStyle(ViewFrameStyle style) {
        _style = style;
    }

    void setEdges(PopupBorderEdges edges);

    virtual void paint() override;

 private:
    ViewFrameStyle _style = VIEW_FRAME_NONE;
    PopupBorderEdges _edges = POPUP_BORDER_ALL;
};
