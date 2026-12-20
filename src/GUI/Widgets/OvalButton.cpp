#include "OvalButton.h"

Widget *OvalButton::widgetAt(Pointi point) {
    if (!Button::widgetAt(point))
        return nullptr;

    Recti area = hitRect();
    Pointi center = area.center();
    int dx = point.x - center.x;
    int dy = point.y - center.y;
    int semiW = area.w / 2;
    int semiH = area.h / 2;
    return 1.0 * dx * dx / (semiW * semiW) + 1.0 * dy * dy / (semiH * semiH) < 1.0 ? this : nullptr;
}
