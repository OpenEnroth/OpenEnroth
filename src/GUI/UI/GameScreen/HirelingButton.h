#pragma once

#include <optional>

#include "GUI/UI/Popups/PopupSource.h"
#include "GUI/Widgets/Button.h"

/**
 * One of the two hireling portraits of the right column. A right press opens the hireling's popup.
 */
class HirelingButton : public Button, public PopupSource {
 public:
    /**
     * @param slot                      0 or 1, counted from the hireling scroll position.
     */
    explicit HirelingButton(int slot);

    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override;
    virtual void paint(Renderer *renderer) override;

 private:
    int _slot = 0;
};
