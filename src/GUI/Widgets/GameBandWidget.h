#pragma once

#include <array>

#include "GUI/Toolkit/CanvasWidget.h"
#include "GUI/Toolkit/ComposedImageWidget.h"
#include "GUI/Toolkit/GridWidget.h"
#include "GUI/Toolkit/Label.h"
#include "GUI/Toolkit/StackWidget.h"

#include "CharacterWidget.h"

/**
 * The band under the 3D view, with the status bar and the four characters in its middle.
 */
class GameBandWidget : public GridWidget {
 public:
    static constexpr int HEIGHT = 128;

    GameBandWidget();
    virtual ~GameBandWidget() override;

    /**
     * Takes the art of the current skin, see `SetUserInterface()`.
     */
    void applySkin();

    /**
     * @return                          Stack of pages in the middle of the band, 468 by 128 art pixels, with `panel()`
     *                                  as the first one.
     */
    [[nodiscard]] StackWidget *slot() {
        return &_slot;
    }

    /**
     * @return                          Page with the status bar and the characters.
     */
    [[nodiscard]] CanvasWidget *panel() {
        return &_panel;
    }

    [[nodiscard]] Label *status() {
        return &_status;
    }

    /**
     * @param index                     Index of a character.
     * @return                          The character's place on the band. Its button does nothing by itself.
     */
    [[nodiscard]] CharacterWidget *character(int index) {
        return &_characters[index];
    }

 private:
    ComposedImageWidget _left;
    ComposedImageWidget _center;
    ComposedImageWidget _right;
    ComposedImageWidget _leftEnd;
    ComposedImageWidget _rightEnd;
    StackWidget _slot;
    CanvasWidget _panel;
    Label _status;
    std::array<CharacterWidget, 4> _characters = {CharacterWidget(0), CharacterWidget(1), CharacterWidget(2), CharacterWidget(3)};
};
