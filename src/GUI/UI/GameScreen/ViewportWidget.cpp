#include "ViewportWidget.h"

#include "Engine/Graphics/LocationFunctions.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Weather.h"

ViewportWidget::ViewportWidget() {
    setId("Game_Viewport");
    setMinSize(VIEW_OPENING_SIZE);
}

void ViewportWidget::placed() {
    Recti rect = this->rect();
    pViewport = Recti(rect.x, rect.y, rect.w + 1, rect.h + 1); // Vanilla's viewport is one pixel larger than the opening.
    pWeather->setSize(artSize());
}

void ViewportWidget::paint(Renderer *renderer) {
    ViewportClickWidget::paint(renderer);
    if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR)
        pWeather->Draw(art());
}
