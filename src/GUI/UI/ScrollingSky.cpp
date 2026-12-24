#include "ScrollingSky.h"

#include <cmath>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Timer.h"

#include "GUI/UiPresentation.h"

ScrollingSky::ScrollingSky() {
    setTransparentForMouseEvents(true);
    _sky = assets->getIcon("MAKESKY");
}

ScrollingSky::~ScrollingSky() = default;

void ScrollingSky::paint(Renderer *renderer) {
    Recti area = rect();
    double scroll = std::fmod(animTimer->time().realtimeSecondsFloat() * 640.0 / 20, 640.0);
    Pointi pixels(static_cast<int>(scroll * renderer->uiTransform().scale), 0); // The sky moves pixel by pixel.
    Recti all(Pointi(0, 0), _sky->size());
    renderer->SetUIClipRect(area);
    renderer->DrawQuad2D(_sky, all, Recti(Pointi(area.x - LEGACY_UI_SIZE.w, area.y + 2), _sky->size()), colorTable.White, pixels);
    renderer->DrawQuad2D(_sky, all, Recti(Pointi(area.x, area.y + 2), _sky->size()), colorTable.White, pixels);
    renderer->ResetUIClipRect();
}
