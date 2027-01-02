#include "InGameScreen.h"

#include "Engine/Party.h"

#include "GUI/Widgets/RightColumnWidget.h"

#include "GameScreen.h"

InGameScreen::InGameScreen() {
    page()->grid()->setRowStretch(0, 1);
    page()->grid()->setColumnStretch(0, 1);
    page()->addChild(&_viewPanel, 0, 0);
    _columnPage.grid()->setRowStretch(0, 1);
    gameScreen()->viewSlot()->addChild(page());
    gameScreen()->viewSlot()->setModal(page(), true);
    gameScreen()->columnSlot()->addChild(&_columnPage);
    gameScreen()->columnSlot()->setModal(&_columnPage, true);
    takeEscape();
}

InGameScreen::~InGameScreen() = default;

void InGameScreen::close() {
    Screen::close();
    takeOut(&_columnPage);
}

void InGameScreen::characterClicked(int index) {
    pParty->setActiveCharacterIndex(index);
}

void InGameScreen::setColumn(RightColumnWidget *column) {
    _columnPage.addChild(column, 0, 0, 2, 1);
    gameScreen()->columnSlot()->setOpaque(&_columnPage, true);
}

void InGameScreen::setLowerPanel(CanvasWidget *panel) {
    panel->setFixedSize({VIEW_MARGINS.right, SHELF_ROW.minSize});
    _columnPage.addChild(panel, 1, 0);
}
