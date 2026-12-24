#pragma once

#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/ComposedPicture.h"
#include "GUI/Widgets/GridPanel.h"

#include "FoodAndGoldCounters.h"
#include "MinimapIcons.h"

/**
 * Right column of a screen that has one of its own: a stone frame with a window in it over a bottom panel with the food
 * and gold counters. The screen's widgets go into the panels below, which are 172 art pixels wide. Vanilla has the
 * column at x = 468.
 */
class ScreenColumn : public GridPanel {
 public:
    ScreenColumn();
    virtual ~ScreenColumn() override;

    /**
     * @return                          Panel under the frame from the column's top to its bottom panel, for what shows
     *                                  through the frame's window, like the paperdoll.
     */
    [[nodiscard]] CanvasPanel *window() {
        return &_window;
    }

    /**
     * @return                          Panel like `window()`, but over the frame.
     */
    [[nodiscard]] CanvasPanel *top() {
        return &_top;
    }

    /**
     * @return                          Panel of vanilla's 352 pixels of the column in `top()`, moved down to stay
     *                                  centered in a taller column. What vanilla put under the column's header goes
     *                                  there, at vanilla's positions.
     */
    [[nodiscard]] CanvasPanel *body() {
        return &_body;
    }

    /**
     * @return                          Panel at the bottom of the column, 128 art pixels high.
     */
    [[nodiscard]] CanvasPanel *bottom() {
        return &_bottom;
    }

    /**
     * Shows the dark tablet of dialogues in the frame's window. The window and the tablet reach down to the bottom
     * panel then, while in a taller column without the tablet flagstones do.
     */
    void showTablet();

    /**
     * Fits the panels to the size that the column is about to get.
     *
     * @param topHeight                 Height of the column above its bottom panel, in art pixels.
     */
    void fit(int topHeight);

 private:
    CanvasPanel _window;
    ComposedPicture _tablet;
    ComposedPicture _frame;
    ComposedPicture _bottomFrame;
    MinimapIcons _minimapIcons;
    CanvasPanel _top;
    CanvasPanel _body;
    CanvasPanel _bottom;
    FoodAndGoldCounters _counters;
};

/**
 * @param height                        Height of a gap in the right column, in art pixels.
 * @return                              Flagstones of the column's frame that fill the gap.
 */
[[nodiscard]] RgbaImage flagstones(int height);
