#include "ArcomageScreen.h"

#include <utility>

#include "Engine/AssetsManager.h"

#include "Arcomage.h"

ArcomageScreen::ArcomageScreen() {
    showAsRootPage(GUI_WHOLE_SCALES);
    page()->addChild(&_board, 0, 0);
    _board.setFocus();
    _stepTimer.timeout().connect(this, &ArcomageGame::step);
    _stepTimer.start(0_ticks, 4_ticks); // 32 times a second.
}

ArcomageScreen::~ArcomageScreen() = default;

void ArcomageScreen::close() {
    ArcomageGame::freeExplosions();
    assets->evict(std::move(pArcomageGame->pGameBackground));
    assets->evict(std::move(pArcomageGame->pSprites));
    Screen::close();
}
