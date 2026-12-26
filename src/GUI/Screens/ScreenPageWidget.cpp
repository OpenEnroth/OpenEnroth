#include "ScreenPageWidget.h"

#include "Engine/Graphics/Renderer/Renderer.h"

#include "Screen.h"

void ScreenPageWidget::paint(Renderer *renderer) {
    renderer->flush2D(); // Draws the text of the screens under this one now, or it would go over this one's pictures.
    GridWidget::paint(renderer);
    renderer->flush2D();
}

bool ScreenPageWidget::wheelEvent(const PlatformWheelEvent *event) {
    return _screen->wheelEvent(event);
}
