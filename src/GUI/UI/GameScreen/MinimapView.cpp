#include "MinimapView.h"

#include <string>

#include "Engine/Graphics/Viewport.h"

#include "GUI/GUIWindow.h"

MinimapView::MinimapView() {
    setMouseTransparent(true);
}

std::string MinimapView::hintAt(Pointi point) const {
    return GameUI_GetMinimapHintText(point - Pointi(rect().w / 2, rect().h / 2)); // The map is drawn around the middle.
}

void MinimapView::paint() {
    GameUI_DrawMinimap(rect(), viewparams->uMinimapZoom);
}
