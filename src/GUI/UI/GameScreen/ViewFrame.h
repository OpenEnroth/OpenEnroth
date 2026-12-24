#pragma once

#include "GUI/UI/PopupBorder.h"
#include "GUI/Widgets/ComposedPicture.h"

#include "Library/Geometry/Size.h"

/**
 * Border around a window's panel in the middle of the 3D view, see `GameScreenOverlay::setViewFrameStyle()`.
 */
enum class ViewFrameStyle {
    VIEW_FRAME_NONE,
    VIEW_FRAME_STONE, // The stone border of popups, 7 art pixels thick.
    VIEW_FRAME_CHAIN, // The gold chain around Town Portal's map, 10 art pixels thick.
};
using enum ViewFrameStyle;

/**
 * @param style                         Border around the panel.
 * @param panelSize                     Size of a window's panel in the middle of the 3D view, in art pixels.
 * @param viewSize                      Size of the 3D view, in art pixels.
 * @return                              Whether the 3D view is wide enough for the border around the panel, false for
 *                                      no border. A view too low for it gets the border's sides, see `ViewFrame`.
 */
[[nodiscard]] bool viewFrameFits(ViewFrameStyle style, Sizei panelSize, Sizei viewSize);

/**
 * Border around a window's panel in the 3D view, in one of the styles of `ViewFrameStyle`. When the view is too low
 * for the whole border, it has only its left and right sides, from the view's top to its bottom.
 */
class ViewFrame : public ComposedPicture {
 public:
    ViewFrame();
    virtual ~ViewFrame() override;

    /**
     * Sizes the border to go around a window's panel, or hides it when the 3D view isn't wide enough for it.
     *
     * @param style                     Border around the panel, `VIEW_FRAME_NONE` for none.
     * @param panelSize                 Size of the panel in the middle of the 3D view, in art pixels.
     * @param viewSize                  Size of the 3D view, in art pixels.
     */
    void fit(ViewFrameStyle style, Sizei panelSize, Sizei viewSize);

    virtual void paint(Renderer *renderer) override;

 private:
    ViewFrameStyle _style = VIEW_FRAME_NONE;
    PopupBorderEdges _edges = POPUP_BORDER_ALL;
};
