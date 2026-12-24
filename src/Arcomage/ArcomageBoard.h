#pragma once

#include "GUI/Widgets/Widget.h"

#include "Library/Geometry/Point.h"
#include "Library/Platform/Interface/PlatformEvents.h"

/**
 * Arcomage's board, which fills its screen. The game's drawing code draws its 640x480 pixels in the middle, scaled by a
 * whole number unless the window is smaller than that. The mouse goes to the game in the board's pixels, also off the
 * board, on the bars around it.
 */
class ArcomageBoard : public Widget {
 public:
    virtual void paint(Renderer *renderer) override;

 protected:
    virtual bool mousePressEvent(const PlatformMouseEvent *event) override;
    virtual bool mouseReleaseEvent(const PlatformMouseEvent *event) override;
    virtual bool mouseMoveEvent(const PlatformMouseEvent *event) override;

    /**
     * Takes the keys of the Arcomage actions and Escape, and while the game asks whether to resign, any key, see
     * `pressKey()`. A held key does nothing again.
     *
     * @param event                     The press.
     * @return                          Whether the board took the key.
     */
    virtual bool keyPressEvent(const PlatformKeyEvent *event) override;

 private:
    /**
     * What a press on the board does, and a move with the button held since then.
     *
     * @param button                    The button, left to play the lit card and right to discard it.
     */
    static void click(PlatformMouseButton button);

    /**
     * What a key does during a game: Escape asks whether to resign, and resigns
     * when asked already, any other key takes the question back, and the Arcomage actions play or discard the lit card
     * or light the card beside it. The game takes one click or key a frame.
     *
     * @param key                       The key pressed.
     */
    static void pressKey(PlatformKey key);

    /**
     * @return                          Where the 640x480 board goes, as of the last layout.
     */
    [[nodiscard]] ArtScale boardArt() const;

 private:
    PlatformMouseButtons _pressedButtons; // Held since a press on the board.
};
