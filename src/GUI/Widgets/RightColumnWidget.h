#pragma once

#include "GUI/Toolkit/CanvasWidget.h"
#include "GUI/Toolkit/ComposedImageWidget.h"
#include "GUI/Toolkit/GridWidget.h"
#include "GUI/Toolkit/StackWidget.h"

#include "FoodAndGoldWidget.h"
#include "MinimapIconsWidget.h"

/**
 * Right column of a screen that has one of its own: a stone frame with a window in it over a bottom panel with the food
 * and gold counters. The screen's widgets go into the containers below, which are 172 art pixels wide. Vanilla has the
 * column at x = 468.
 */
class RightColumnWidget : public GridWidget {
 public:
    RightColumnWidget();
    virtual ~RightColumnWidget() override;

    /**
     * @return                          Container under the frame, from the column's top to its bottom panel, for what
     *                                  shows through the frame's window, like the paperdoll.
     */
    [[nodiscard]] CanvasWidget *opening() {
        return &_opening;
    }

    /**
     * @return                          Container like `opening()`, but over the frame.
     */
    [[nodiscard]] CanvasWidget *top() {
        return &_top;
    }

    /**
     * @return                          Panel at the bottom of the column, 128 art pixels high.
     */
    [[nodiscard]] CanvasWidget *bottom() {
        return &_bottom;
    }

    /**
     * Shows the dark tablet of dialogues in the frame's window. The window and the tablet reach down to the bottom
     * panel then, while in a taller column without the tablet flagstones do.
     *
     * @return                          Container over the tablet for the pages of the dialogue, see `ColumnPageWidget`.
     */
    [[nodiscard]] StackWidget *showTablet();

 private:
    CanvasWidget _opening;
    ComposedImageWidget _tablet;
    ComposedImageWidget _frame;
    ComposedImageWidget _bottomFrame;
    MinimapIconsWidget _minimapIcons;
    CanvasWidget _top;
    StackWidget _pages;
    CanvasWidget _bottom;
    FoodAndGoldWidget _foodAndGold;
};

/**
 * @param height                        Height of a gap in the right column, in art pixels.
 * @return                              Flagstones of the column's frame that fill the gap.
 */
[[nodiscard]] RgbaImage flagstones(int height);
