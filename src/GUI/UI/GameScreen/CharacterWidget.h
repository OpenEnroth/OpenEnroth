#pragma once

#include <array>
#include <optional>

#include "GUI/UI/Popups/PopupSource.h"
#include "GUI/Widgets/CanvasWidget.h"
#include "GUI/Widgets/Widget.h"

#include "CharacterButton.h"

/**
 * Places of the characters on the band's panel of 468 by 128 art pixels.
 */
inline constexpr std::array<Pointi, 4> CHARACTER_POSITIONS = {Pointi(23, 28), Pointi(138, 28), Pointi(253, 28), Pointi(368, 28)};

/**
 * Where a character's portrait is in the character's place.
 */
inline constexpr Pointi CHARACTER_PORTRAIT_OFFSET = {6, 3};

/**
 * A character's place on the band: the portrait with its alert and selection frame, the health and mana bars and the
 * buff icons. A right press opens the character's popup.
 */
class CharacterWidget : public CanvasWidget, public PopupSource {
 public:
    explicit CharacterWidget(int index);

    [[nodiscard]] Button *button() {
        return &_button;
    }

    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override;

 protected:
    virtual void paintBackground(Renderer *renderer) override;

 private:
    int _index = 0;
    CharacterButton _button;
    Widget _health; // Where the bars are, for their hint.
    Widget _mana;
};
