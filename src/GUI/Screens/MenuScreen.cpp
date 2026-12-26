#include "MenuScreen.h"

#include <cassert>
#include <functional>

#include "GUI/Toolkit/Gui.h"
#include "GUI/UiPresentation.h"

#include "Io/InputEnums.h"

#include "GameMenuScreen.h"
#include "GameScreen.h"
#include "OpenScreens.h"

MenuScreen::MenuScreen(MenuPlace place) {
    if (place == MENU_ALONE) {
        showAsRootPage();
    } else {
        gui()->root()->addChild(page());
        gui()->root()->setModal(page(), true);
        page()->grid()->setMargins(VIEW_MARGINS);
        page()->grid()->setRow(0, {.stretch = 1});
        page()->grid()->setColumn(0, {.stretch = 1});
        page()->addChild(&_viewPanel, 0, 0);
        _viewPanel.setFrameStyle(VIEW_FRAME_STONE);
    }
    takeEscape();
    _quickLoad.setActions({INPUT_ACTION_QUICK_LOAD});
    _quickLoad.activated().connect(this, [this] { _quickLoadRequested.emit(); });
}

MenuScreen::~MenuScreen() = default;

void MenuScreen::escape() {
    showGameMenu();
}

void MenuScreen::leaveMenu(const std::function<void()> &action) {
    action();
    pGUIWindow_CurrentMenu = nullptr;
}
