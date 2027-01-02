#pragma once

#include <optional>

#include "Library/Layout/ScrollLayout.h"

#include "ContainerWidget.h"
#include "ScrollBar.h"

/**
 * How far the scroll bar of a `ScrollArea` moves for an art pixel. It's more than one, so that a glide is smooth when
 * the interface is drawn larger than its art.
 */
inline constexpr int SCROLL_UNITS_PER_PIXEL = 16;

/**
 * How a `ScrollArea` gets to a part of its widget.
 */
enum class ScrollMotion {
    SCROLL_GLIDE,
    SCROLL_JUMP // At once.
};
using enum ScrollMotion;

/**
 * Container that shows a part of one widget that can be taller than the container is, as `QScrollArea`. The widget is
 * as wide as the area. The player scrolls it with the mouse wheel or a touchpad over the area and with the
 * scroll bar.
 */
class ScrollArea : public ContainerWidget {
 public:
    ScrollArea();
    virtual ~ScrollArea() override;

    /**
     * @param widget                    The one widget that the area shows.
     */
    void setWidget(Widget *widget);

    /**
     * @return                          Scroll bar whose value is how far down the widget is scrolled,
     *                                  `SCROLL_UNITS_PER_PIXEL` for each art pixel, as
     *                                  `QAbstractScrollArea::verticalScrollBar()`. It isn't a child of the area.
     *                                  Whoever has the area adds the bar to the tree, also when it's hidden, because
     *                                  it glides by the clock of the `Gui`.
     */
    [[nodiscard]] ScrollBar *scrollBar() {
        return &_scrollBar;
    }

    /**
     * Sets how far the player's steps scroll. A notch of the wheel and an arrow of the scroll bar scroll a line of the
     * widget, and a page is the height of the area without a line, so that a line that was cut is shown whole.
     *
     * @param height                    Height of a line, in art pixels.
     * @param spacing                   Space between two lines, in art pixels.
     */
    void setLineStep(int height, int spacing);

    /**
     * Scrolls a part of the widget to the top of the area with the next layout, without a glide. It goes no further
     * than the end of the widget.
     *
     * @param top                       Top edge of the part, in art pixels from the top of the widget.
     */
    void showAtTop(int top);

    /**
     * Scrolls with the next layout just as far as it takes to show all of a part of the widget.
     *
     * @param top                       Top edge of the part, in art pixels from the top of the widget.
     * @param height                    Height of the part, not above the height of the area.
     * @param motion                    How it gets there.
     */
    void ensureVisible(int top, int height, ScrollMotion motion);

    virtual void paint(Renderer *renderer) override;
    virtual void placed() override;

 protected:
    virtual bool wheelEvent(const PlatformWheelEvent *event) override;

 private:
    struct Request {
        int top = 0;
        int height = 0;
        bool toTop = false; // Whether it's from `showAtTop()`.
        ScrollMotion motion = SCROLL_JUMP;
    };

    void scroll(const Request &request);

    /**
     * Moves the widget to where the scroll bar says.
     */
    void updateOffset();

 private:
    ScrollLayout _scroll;
    ScrollBar _scrollBar;
    int _lineHeight = 1;
    int _lineSpacing = 0;
    std::optional<Request> _request; // For after the next layout, which can change how tall the widget is.
};
