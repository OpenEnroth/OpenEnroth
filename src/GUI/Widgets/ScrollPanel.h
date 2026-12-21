#pragma once

#include "CanvasPanel.h"

class ScrollBar;

/**
 * Panel with a list that a scroll bar scrolls, which turns the mouse wheel over any of its children into scrolling.
 */
class ScrollPanel : public CanvasPanel {
 public:
    void setScrollBar(ScrollBar *scrollBar) {
        _scrollBar = scrollBar;
    }

    virtual bool wheelEvent(const WidgetWheelEvent &event) override;

 private:
    ScrollBar *_scrollBar = nullptr;
};
