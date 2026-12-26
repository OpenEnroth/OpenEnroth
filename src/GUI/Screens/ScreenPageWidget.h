#pragma once

#include "GUI/Toolkit/GridWidget.h"

class Screen;

/**
 * Page of a `Screen` that stands for it in the widget tree, see `Screen::page()`. The screen takes the wheel that its
 * widgets leave.
 */
class ScreenPageWidget : public GridWidget {
 public:
    explicit ScreenPageWidget(Screen *screen) : _screen(screen) {}

    [[nodiscard]] Screen *screen() const {
        return _screen;
    }

    virtual void paint(Renderer *renderer) override;

 protected:
    virtual bool wheelEvent(const PlatformWheelEvent *event) override;

 private:
    Screen *_screen;
};
