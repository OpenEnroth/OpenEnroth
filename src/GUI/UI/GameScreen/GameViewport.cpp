#include "GameViewport.h"

#include "Engine/Graphics/Viewport.h"

GameViewport::GameViewport() {
    setId("Game_Viewport");
    setMessage(UIMSG_MouseLeftClickInGame);
    box().setMinSize(VIEW_OPENING_SIZE);
}

Recti GameViewport::hitRect() const {
    Recti result = rect();
    return Recti(result.x - 1, result.y, result.w + 1, result.h); // Vanilla's click area starts a unit left of the opening.
}

void GameViewport::placed() {
    Recti rect = this->rect();
    pViewport = Recti(rect.x, rect.y, rect.w + 1, rect.h + 1); // Vanilla's viewport is one unit larger than the opening.
}

void GameViewport::unplaced() {
    pViewport = LEGACY_VIEWPORT;
}
