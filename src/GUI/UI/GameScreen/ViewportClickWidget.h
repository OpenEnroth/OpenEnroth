#pragma once

#include <optional>

#include "GUI/UI/Popups/PopupSource.h"
#include "GUI/Widgets/Widget.h"

#include "Library/Signals/Signal.h"

/**
 * Takes the mouse over the 3D view. A right press on a monster or on an item in the world opens its popup.
 */
class ViewportClickWidget : public Widget, public PopupSource {
 public:
    /**
     * @return                          Signal for a press of the left mouse button.
     */
    [[nodiscard]] SignalView<> &clicked() {
        return _clicked;
    }

    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override;

 protected:
    virtual bool mousePressEvent(const PlatformMouseEvent *event) override;

 private:
    Signal<> _clicked;
};
