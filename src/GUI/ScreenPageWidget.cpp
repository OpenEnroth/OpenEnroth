#include "ScreenPageWidget.h"

#include <optional>

#include "Engine/Graphics/Renderer/Renderer.h"

#include "Screen.h"

std::optional<PopupSubject> ScreenPageWidget::popupSubjectAt(Pointi point) {
    return _screen->popupSubjectAt(point);
}

void ScreenPageWidget::paint(Renderer *renderer) {
    renderer->flush2D(); // The text of the screens under this one, which would go over its pictures.
    GridWidget::paint(renderer);
    renderer->flush2D();
}

void ScreenPageWidget::paintBackground(Renderer *renderer) {
    _screen->paint(renderer);
}

bool ScreenPageWidget::wheelEvent(const PlatformWheelEvent *event) {
    return _screen->wheelEvent(event);
}
