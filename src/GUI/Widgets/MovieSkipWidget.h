#pragma once

#include "GUI/Toolkit/Widget.h"

#include "Library/Signals/Signal.h"

/**
 * Takes every key and every press of a mouse button while a movie plays.
 */
class MovieSkipWidget : public Widget {
 public:
    /**
     * @return                          Signal for each press. The repeats of a held key don't emit it.
     */
    [[nodiscard]] SignalView<> &skipped() {
        return _skipped;
    }

 protected:
    virtual bool keyPressEvent(const PlatformKeyEvent *event) override;
    virtual bool mousePressEvent(const PlatformMouseEvent *event) override;

 private:
    Signal<> _skipped;
};
