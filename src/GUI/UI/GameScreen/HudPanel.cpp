#include "HudPanel.h"

#include "GUI/Widgets/Gui.h"

HudPanel::HudPanel(const Recti &legacyRect) : _legacyRect(legacyRect) {
    setFixedSize(legacyRect.size());
}

Pointi HudPanel::offset() const {
    return gui()->root()->art().toArt(rect().topLeft()) - _legacyRect.topLeft();
}
