#include "GameViewport.h"

#include "Engine/EngineGlobals.h"
#include "Engine/Graphics/LocationFunctions.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Weather.h"
#include "Engine/mm7_data.h"

#include "GUI/GUIWindow.h"

GameViewport::GameViewport() {
    setId("Game_Viewport");
    setMinSize(VIEW_OPENING_SIZE);
}

Recti GameViewport::hitRect() const {
    Recti result = rect();
    return Recti(result.x - 1, result.y, result.w + 1, result.h); // Vanilla's click area starts a unit left of the opening.
}

void GameViewport::placed() {
    Recti rect = this->rect();
    pViewport = Recti(rect.x, rect.y, rect.w + 1, rect.h + 1); // Vanilla's viewport is one unit larger than the opening.
}

void GameViewport::paint(Renderer *renderer) {
    Button::paint(renderer);
    if (current_screen_type == SCREEN_GAME && uCurrentlyLoadedLevelType == LEVEL_OUTDOOR)
        pWeather->Draw();
}
