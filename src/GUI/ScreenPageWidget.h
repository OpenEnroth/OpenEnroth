#pragma once

#include <optional>

#include "GUI/UI/Popups/PopupSource.h"
#include "GUI/Widgets/GridWidget.h"

class Screen;

/**
 * Page of a `Screen` that stands for it in the widget tree, see `Screen::page()`. What its widgets don't do, the screen
 * does: it paints under them, and takes the wheel and the right presses that they leave.
 */
class ScreenPageWidget : public GridWidget, public PopupSource {
 public:
    explicit ScreenPageWidget(Screen *screen) : _screen(screen) {}

    [[nodiscard]] Screen *screen() const {
        return _screen;
    }

    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override;
    virtual void paint(Renderer *renderer) override;

 protected:
    virtual void paintBackground(Renderer *renderer) override;
    virtual bool wheelEvent(const PlatformWheelEvent *event) override;

 private:
    Screen *_screen;
};
