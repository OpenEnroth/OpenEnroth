#include "ViewportIconsWidget.h"

#include <memory>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/TurnBasedOverlay.h"
#include "Engine/Party.h"
#include "Engine/Tables/IconFrameTable.h"
#include "Engine/Timer.h"
#include "Engine/mm7_data.h"

#include "Media/MediaPlayer.h"

#include "InterfaceArt.h"

/**
 * @return                              Time of the Fly and Water Walk animations.
 */
static Duration flyAndWaterWalkFrameTime() {
    return animTimer->time() * 50 / 128; // Purposefully slower than what's in the data files.
}

static void drawFlyIcon(const ArtScale &art) {
    if (!pParty->FlyActive())
        return;

    Duration time = pParty->bFlying ? flyAndWaterWalkFrameTime() : 0_ticks;
    std::shared_ptr<GraphicsImage> icon = pIconsFrameTable->animationFrame(uIconIdx_FlySpell, time);
    render->DrawQuad2D(icon, art.rect(Pointi(), icon->size()));
}

static void drawWaterWalkIcon(const ArtScale &art) {
    if (!pParty->WaterWalkActive())
        return;

    Duration time = (pParty->uFlags & PARTY_FLAG_STANDING_ON_WATER) ? flyAndWaterWalkFrameTime() : 0_ticks;
    std::shared_ptr<GraphicsImage> icon = pIconsFrameTable->animationFrame(uIconIdx_WaterWalk, time);
    render->DrawQuad2D(icon, art.rect(Pointi(), icon->size()));
}

ViewportIconsWidget::ViewportIconsWidget() {
    setTransparentForMouseEvents(true);
}

void ViewportIconsWidget::paint(Renderer *renderer) {
    Sizei view = artSize();
    if (_showsMovementSpells) {
        drawFlyIcon(art());
        drawWaterWalkIcon(art().translated({view.w - 72, 0}));
    }
    if (!pMovie_Track)
        turnBasedOverlay.draw(art().translated({view.w - 74, view.h - 64}));
}
