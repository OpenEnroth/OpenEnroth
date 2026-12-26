#pragma once

#include <optional>

#include "GUI/Toolkit/GridWidget.h"
#include "GUI/Widgets/PopupSource.h"

class Screen;

/**
 * Page of a `Screen` that stands for it in the widget tree, see `Screen::page()`. The screen takes the
 * wheel and the right presses that its widgets leave.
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
    virtual bool wheelEvent(const PlatformWheelEvent *event) override;

 private:
    Screen *_screen;
};
