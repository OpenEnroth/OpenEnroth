#include "ViewportIconsWidget.h"

#include <memory>
#include <optional>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/TurnBasedOverlay.h"
#include "Engine/Party.h"
#include "Engine/Tables/IconFrameTable.h"
#include "Engine/Timer.h"
#include "Engine/mm7_data.h"

#include "GUI/GUIWindow.h"

#include "Media/MediaPlayer.h"

/**
 * @return                              Time of the Fly and Water Walk animations, or nothing on screens that don't
 *                                      show them.
 */
static std::optional<Duration> flyAndWaterWalkFrameTime() {
    if (currentScreenType() != SCREEN_GAME && currentScreenType() != SCREEN_NPC_DIALOGUE)
        return std::nullopt;
    return animTimer->time() * 50 / 128; // Purposefully slower than what's in the data files.
}

static void drawFlyIcon(const ArtScale &art) {
    std::optional<Duration> frameTime = flyAndWaterWalkFrameTime();
    if (!frameTime || !pParty->FlyActive())
        return;

    Duration time = pParty->bFlying ? *frameTime : 0_ticks;
    std::shared_ptr<GraphicsImage> icon = pIconsFrameTable->animationFrame(uIconIdx_FlySpell, time);
    render->DrawQuad2D(icon, art.rect(Pointi(), icon->size()));
}

static void drawWaterWalkIcon(const ArtScale &art) {
    std::optional<Duration> frameTime = flyAndWaterWalkFrameTime();
    if (!frameTime || !pParty->WaterWalkActive())
        return;

    Duration time = (pParty->uFlags & PARTY_FLAG_STANDING_ON_WATER) ? *frameTime : 0_ticks;
    std::shared_ptr<GraphicsImage> icon = pIconsFrameTable->animationFrame(uIconIdx_WaterWalk, time);
    render->DrawQuad2D(icon, art.rect(Pointi(), icon->size()));
}

ViewportIconsWidget::ViewportIconsWidget() {
    setTransparentForMouseEvents(true);
}

void ViewportIconsWidget::paint(Renderer *renderer) {
    Sizei view = artSize();
    drawFlyIcon(art());
    drawWaterWalkIcon(art().translated({view.w - 72, 0}));
    if (!pMovie_Track)
        turnBasedOverlay.draw(art().translated({view.w - 74, view.h - 64}));
}
