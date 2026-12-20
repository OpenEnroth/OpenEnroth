#include "ViewportIcons.h"

#include "Engine/Graphics/TurnBasedOverlay.h"

#include "GUI/GUIWindow.h"

#include "Media/MediaPlayer.h"

ViewportIcons::ViewportIcons() {
    setMouseTransparent(true);
}

void ViewportIcons::paint() {
    Recti view = rect();
    GameUI_DrawFlyIcon(view.topLeft());
    GameUI_DrawWaterWalkIcon(Pointi(view.x + view.w - 72, view.y));
    if (!pMovie_Track)
        turnBasedOverlay.draw(Pointi(view.x + view.w - 74, view.y + view.h - 64));
}
