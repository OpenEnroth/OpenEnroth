#include "GameScreenOverlay.h"

#include "GUI/UI/UIGameScreen.h"

#include "ScreenColumn.h"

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
}

void GameScreenOverlay::setColumn(ScreenColumn *column) {
    _columnPage.addChild(column, 0, 0, 2, 1);
    gameScreen()->columnSlot()->setOpaque(&_columnPage, true);
}

void GameScreenOverlay::setLowerPanel(CanvasPanel *panel) {
    panel->setFixedSize({VIEW_MARGINS.right, SHELF_ROW.minSize});
    _columnPage.addChild(panel, 1, 0);
}
