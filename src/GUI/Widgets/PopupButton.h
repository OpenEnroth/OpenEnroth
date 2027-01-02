#pragma once

#include <functional>
#include <optional>
#include <utility>

#include "GUI/Toolkit/Button.h"

#include "Library/Geometry/Point.h"

#include "PopupSource.h"

/**
 * Button with a popup for the right mouse button.
 */
class PopupButton : public Button, public PopupSource {
 public:
    /**
     * @param subject                   Function that returns what the popup is about, or nothing when there's none.
     *                                  Called while the right mouse button is held over the button.
     */
    void setPopup(std::function<std::optional<PopupSubject>()> subject) {
        _subject = std::move(subject);
    }

    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override {
        return _subject ? _subject() : std::nullopt;
    }

 private:
    std::function<std::optional<PopupSubject>()> _subject;
};
