#include "OvalButton.h"

bool OvalButton::hitTest(Pointi point) const {
    if (!Button::hitTest(point))
        return false;

    Recti area = hitRect();
    Pointi center = area.center();
    int dx = point.x - center.x;
    int dy = point.y - center.y;
    int semiW = area.w / 2;
    int semiH = area.h / 2;
    return 1.0 * dx * dx / (semiW * semiW) + 1.0 * dy * dy / (semiH * semiH) < 1.0;
}
