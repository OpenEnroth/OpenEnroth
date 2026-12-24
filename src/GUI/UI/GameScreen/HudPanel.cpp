#include "HudPanel.h"

HudPanel::HudPanel(const Recti &legacyRect) : _legacyRect(legacyRect) {
    setFixedSize(legacyRect.size());
}

Pointi HudPanel::offset() const {
    return rect().topLeft() - _legacyRect.topLeft();
}
