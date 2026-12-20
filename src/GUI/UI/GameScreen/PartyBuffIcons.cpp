#include "PartyBuffIcons.h"

#include "GUI/GUIWindow.h"

PartyBuffIcons::PartyBuffIcons() {
    setMouseTransparent(true);
}

void PartyBuffIcons::paint() {
    GameUI_DrawPartyBuffIcons(rect().topLeft());
}
