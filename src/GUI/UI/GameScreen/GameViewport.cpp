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

void GameViewport::placed() {
    Recti rect = this->rect();
    pViewport = Recti(rect.x, rect.y, rect.w + 1, rect.h + 1); // Vanilla's viewport is one pixel larger than the opening.
}

void GameViewport::paint(Renderer *renderer) {
    Button::paint(renderer);
    if (current_screen_type == SCREEN_GAME && uCurrentlyLoadedLevelType == LEVEL_OUTDOOR)
        pWeather->Draw(art(), artSize());
}
