#include "MinimapCompassWidget.h"

#include <cmath>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Party.h"

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Rect.h"

#include "GUI/Screens/GameUi.h"

MinimapCompassWidget::MinimapCompassWidget() {
    setTransparentForMouseEvents(true);
}

void MinimapCompassWidget::paint(Renderer *renderer) {
    renderer->SetUIClipRect(rect());
    Recti strip = art().rect(Pointi(-256, 0), game_ui_minimap_compass->size());
    strip.x += std::lround(pParty->_viewYaw * 0.1171875 * art().factor);
    renderer->DrawQuad2D(game_ui_minimap_compass, strip);
    renderer->ResetUIClipRect();
}
