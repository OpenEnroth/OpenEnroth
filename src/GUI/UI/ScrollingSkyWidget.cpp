#include "ScrollingSkyWidget.h"

#include <cmath>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Timer.h"

ScrollingSkyWidget::ScrollingSkyWidget() {
    setTransparentForMouseEvents(true);
    _sky = assets->getIcon("MAKESKY");
}

ScrollingSkyWidget::~ScrollingSkyWidget() = default;

void ScrollingSkyWidget::paint(Renderer *renderer) {
    ArtScale art = this->art();
    double scroll = std::fmod(animTimer->time().realtimeSecondsFloat() * 640.0 / 20, 640.0);
    art.origin.x += static_cast<int>(scroll * art.factor); // The sky moves pixel by pixel.
    renderer->SetUIClipRect(rect());
    renderer->DrawQuad2D(_sky, art.rect(Pointi(-640, 2), _sky->size()));
    renderer->DrawQuad2D(_sky, art.rect(Pointi(0, 2), _sky->size()));
    renderer->ResetUIClipRect();
}
