#pragma once

#include "GUI/Widgets/Widget.h"

class SpriteFrame;

/**
 * Portrait of a monster, 128 art pixels square, on black and in a frame one pixel wide outside it.
 */
class MonsterDoll : public Widget {
 public:
    /**
     * @param frame                     Frame of the monster's sprite.
     * @param yOffset                   Where the sprite's top is in the portrait, in art pixels.
     */
    MonsterDoll(SpriteFrame *frame, int yOffset);

    virtual void paint(Renderer *renderer) override;

 private:
    SpriteFrame *_frame = nullptr;
    int _yOffset = 0;
};
