#pragma once

#include "GUI/Widgets/HintArea.h"
#include "GUI/Widgets/OvalButton.h"
#include "GUI/Widgets/CanvasPanel.h"

/**
 * A character's place on the band: the portrait with its alert and selection frame, the health and mana bars and the
 * buff icons.
 */
class CharacterSlot : public CanvasPanel {
 public:
    explicit CharacterSlot(int index);

    [[nodiscard]] Button *portrait() {
        return &_portrait;
    }

 protected:
    virtual void paintBackground(Renderer *renderer) override;

 private:
    int _index = 0;
    OvalButton _portrait;
    HintArea _health;
    HintArea _mana;
};
