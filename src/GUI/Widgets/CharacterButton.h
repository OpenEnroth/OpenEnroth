#pragma once

#include <optional>

#include "GUI/Toolkit/OvalButton.h"

#include "PopupSource.h"

/**
 * Where a character's portrait on the band takes the mouse, with the character's key. The portrait itself is drawn by
 * `CharacterWidget`. A right press uses the item that the party holds on the character, or opens the character's popup.
 */
class CharacterButton : public OvalButton, public PopupSource {
 public:
    explicit CharacterButton(int index);

    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override;

 protected:
    virtual bool mousePressEvent(const PlatformMouseEvent *event) override;

 private:
    int _index = 0;
};
