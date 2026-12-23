#pragma once

#include "GUI/Widgets/Widget.h"

#include "Library/Geometry/Point.h"
#include "Library/Platform/Interface/PlatformEnums.h"

/**
 * Arcomage's board, which fills its screen. The game's drawing code draws it in 640x480 units in the middle, and the
 * mouse goes to the game in the same units, also off the board, on the bars around it.
 */
class ArcomageBoard : public Widget {
 public:
    ArcomageBoard();

    virtual void paint() override;
    virtual bool mousePressEvent(const WidgetMouseEvent &event) override;
    virtual void mouseReleaseEvent(const WidgetMouseEvent &event) override;
    virtual void mouseMoveEvent(const WidgetMouseEvent &event) override;

    /**
     * Takes the keys of the Arcomage actions and Escape, and while the game asks whether to resign, any key, see
     * `pressKey()`. A held key does nothing again.
     *
     * @param event                     The press.
     * @return                          Whether the board took the key.
     */
    virtual bool keyPressEvent(const WidgetKeyEvent &event) override;

 private:
    /**
     * What a press on the board does, and a move with the button held since then.
     *
     * @param button                    The button, left to play the lit card and right to discard it.
     */
    static void click(PlatformMouseButton button);

    /**
     * What a key does during a game, where the frame runs deferred calls: Escape asks whether to resign, and resigns
     * when asked already, any other key takes the question back, and the Arcomage actions play or discard the lit card
     * or light the card beside it. The game takes one click or key a frame.
     *
     * @param event                     The press.
     */
    static void pressKey(const WidgetKeyEvent &event);

    /**
     * @return                          Top left corner of the 640x480 board in interface units, as of the last layout.
     */
    [[nodiscard]] Pointi boardOrigin() const;

 private:
    PlatformMouseButtons _pressedButtons; // Held since a press on the board.
};
