#include "MinimapCompass.h"

#include <cmath>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Party.h"

#include "GUI/UI/UIGame.h"

MinimapCompass::MinimapCompass() {
    setTransparentForMouseEvents(true);
}

void MinimapCompass::paint(Renderer *renderer) {
    Recti rect = this->rect();
    renderer->SetUIClipRect(rect);
    Recti strip(Pointi(rect.x - 256, rect.y), game_ui_minimap_compass->size());
    Pointi slide(std::lround(pParty->_viewYaw * 0.1171875 * renderer->uiTransform().scale), 0); // In pixels, so that it slides smoothly at any scale.
    renderer->DrawQuad2D(game_ui_minimap_compass, Recti(Pointi(0, 0), strip.size()), strip, colorTable.White, slide);
    renderer->ResetUIClipRect();
}
