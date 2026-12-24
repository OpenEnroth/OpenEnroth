#include "GameScreenOverlay.h"

#include "GUI/UI/UIGameScreen.h"

GameScreenOverlay::GameScreenOverlay() {
    page()->grid()->setRow(0, {.stretch = 1});
    page()->grid()->setColumn(0, {.stretch = 1});
    page()->addChild(&_viewPanel, 0, 0);
    _columnPage.grid()->setRow(0, {.stretch = 1});
    gameScreen()->viewSlot()->addChild(page());
    gameScreen()->viewSlot()->setModal(page(), true);
    gameScreen()->columnSlot()->addChild(&_columnPage);
    gameScreen()->columnSlot()->setModal(&_columnPage, true);
    takeEscape();
}

GameScreenOverlay::~GameScreenOverlay() = default;

void GameScreenOverlay::close() {
    GUIWindow::close();
    takeOut(&_columnPage);
    takeOut(&_band);
}

ScreenColumn *GameScreenOverlay::column() {
    if (!_column.parent()) {
        _columnPage.addChild(&_column, 0, 0, 2, 1);
        gameScreen()->columnSlot()->setOpaque(&_columnPage, true);
    }
    return &_column;
}

CanvasPanel *GameScreenOverlay::lower() {
    if (!_lower.parent()) {
        _lower.setFixedSize({172, 166});
        _columnPage.addChild(&_lower, 1, 0);
    }
    return &_lower;
}

CanvasPanel *GameScreenOverlay::band() {
    if (!_band.parent()) {
        _band.setBackgroundTransparentForMouseEvents(true);
        gameScreen()->bandSlot()->addChild(&_band);
    }
    return &_band;
}
