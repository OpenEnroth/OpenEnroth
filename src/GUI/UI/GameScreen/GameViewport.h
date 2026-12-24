#pragma once

#include "GUI/Widgets/Button.h"

/**
 * The 3D view of the game screen. `pViewport` follows its rectangle, and clicks on it go to the game.
 */
class GameViewport : public Button {
 public:
    GameViewport();

    [[nodiscard]] virtual Recti hitRect() const override;
    virtual void placed() override;
    virtual void paint(Renderer *renderer) override;
};
