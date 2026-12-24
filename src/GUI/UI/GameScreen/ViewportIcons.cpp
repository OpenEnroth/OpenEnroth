#include "ViewportIcons.h"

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
    if (current_screen_type != SCREEN_GAME && current_screen_type != SCREEN_NPC_DIALOGUE)
        return std::nullopt;
    return animTimer->time() * 50 / 128; // Purposefully slower than what's in the data files.
}

static void drawFlyIcon(Pointi position) {
    std::optional<Duration> frameTime = flyAndWaterWalkFrameTime();
    if (!frameTime || !pParty->FlyActive())
        return;

    Duration time = pParty->bFlying ? *frameTime : 0_ticks;
    render->DrawQuad2D(pIconsFrameTable->animationFrame(uIconIdx_FlySpell, time), position);
}

static void drawWaterWalkIcon(Pointi position) {
    std::optional<Duration> frameTime = flyAndWaterWalkFrameTime();
    if (!frameTime || !pParty->WaterWalkActive())
        return;

    Duration time = (pParty->uFlags & PARTY_FLAG_STANDING_ON_WATER) ? *frameTime : 0_ticks;
    render->DrawQuad2D(pIconsFrameTable->animationFrame(uIconIdx_WaterWalk, time), position);
}

ViewportIcons::ViewportIcons() {
    setTransparentForMouseEvents(true);
}

void ViewportIcons::paint(Renderer *renderer) {
    Recti view = rect();
    drawFlyIcon(view.topLeft());
    drawWaterWalkIcon(Pointi(view.x + view.w - 72, view.y));
    if (!pMovie_Track)
        turnBasedOverlay.draw(Pointi(view.x + view.w - 74, view.y + view.h - 64));
}
