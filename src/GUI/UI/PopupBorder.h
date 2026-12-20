#pragma once

#include "GUI/Widgets/Widget.h"

#include "Library/Geometry/Rect.h"

/**
 * Which edges of a popup border are drawn.
 */
enum class PopupBorderEdges {
    POPUP_BORDER_ALL,
    POPUP_BORDER_SIDES, // The left and the right edge, from the top to the bottom.
};
using enum PopupBorderEdges;

/**
 * Draws the stone border of popups in the party's skin around the inside of a rectangle.
 *
 * @param area                          Rectangle in units.
 * @param edges                         Which edges to draw.
 */
void drawPopupBorder(const Recti &area, PopupBorderEdges edges);

/**
 * Stone border of popups in the party's skin, around the inside of the widget's rectangle. Its stone is 7 units thick
 * on every side.
 */
class PopupBorder : public Widget {
 public:
    void setEdges(PopupBorderEdges edges) {
        _edges = edges;
    }

    virtual void paint() override;

 private:
    PopupBorderEdges _edges = POPUP_BORDER_ALL;
};
