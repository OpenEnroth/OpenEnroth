#pragma once

#include <optional>

#include "GUI/UI/Popups/PopupSource.h"
#include "GUI/Widgets/Button.h"

class PaperdollWidget;

/**
 * Takes the mouse over a `PaperdollWidget`, which is drawn under the frame of the column. A right press uses the potion
 * or the reagent that the party holds on the item there, see `useHeldItemOn()`, or opens the item's popup.
 */
class PaperdollClickWidget : public Button, public PopupSource {
 public:
    /**
     * @param paperdoll                 The paperdoll, has to outlive the widget.
     */
    explicit PaperdollClickWidget(const PaperdollWidget *paperdoll) : _paperdoll(paperdoll) {}

    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override;

 protected:
    virtual bool mousePressEvent(const PlatformMouseEvent *event) override;

 private:
    const PaperdollWidget *_paperdoll;
};
