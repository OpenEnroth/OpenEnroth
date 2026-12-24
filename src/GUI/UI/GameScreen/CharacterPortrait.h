#pragma once

#include <optional>

#include "GUI/UI/Popups/PopupSource.h"
#include "GUI/Widgets/OvalButton.h"

/**
 * Where a character's portrait on the band takes the mouse, with the character's key. The portrait itself is drawn by
 * `CharacterSlot`. A right press uses the item that the party holds on the character, or opens the character's popup.
 */
class CharacterPortrait : public OvalButton, public PopupSource {
 public:
    /**
     * @param index                     Index of the character.
     */
    explicit CharacterPortrait(int index);

    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override;
    virtual bool mousePressEvent(const PlatformMouseEvent *event) override;

 private:
    int _index = 0;
};
