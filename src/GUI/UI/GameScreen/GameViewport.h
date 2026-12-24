#pragma once

#include "WorldButton.h"

/**
 * The 3D view of the game screen. `pViewport` follows its rectangle, and clicks on it go to the game.
 */
class GameViewport : public WorldButton {
 public:
    GameViewport();

    virtual void placed() override;
    virtual void paint(Renderer *renderer) override;
};
