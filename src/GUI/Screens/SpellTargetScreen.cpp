#include "SpellTargetScreen.h"

#include <algorithm>
#include <cassert>
#include <iterator>
#include <vector>

#include "Engine/Engine.h"
#include "Engine/Spells/CastSpellInfo.h"
#include "Engine/Timer.h"

#include "Io/Mouse.h"

#include "GUI/GUIWindow.h"
#include "GUI/Widgets/StatusBar.h"

#include "GameScreen.h"

SpellTargetScreen::SpellTargetScreen(CastSpellInfo *spellInfo) : _spellInfo(spellInfo) {
    assert(spellInfo);

    gameTimer->setPaused(true);
    mouse->SetCursorImage("MICON2");
    engine->_statusBar->setEvent(LSTR_SELECT_TARGET);
}

void SpellTargetScreen::escape() {
    std::vector<InGameScreen *> overlays = gameScreen()->overlays();
    auto below = std::next(std::ranges::find(overlays, this));
    if (below != overlays.end()) {
        (*below)->escape();
    } else {
        closeTargetedSpellWindow();
    }
}
