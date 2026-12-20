#include "MinimapIcons.h"

#include "GUI/GUIWindow.h"

MinimapIcons::MinimapIcons() {
    setMouseTransparent(true);
}

void MinimapIcons::paint() {
    GameUI_DrawTorchlightAndWizardEye(rect().topLeft());
}
