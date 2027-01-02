#include "MenuScreen.h"

#include <cassert>
#include <functional>
#include <memory>

#include "Engine/AssetsManager.h"
#include "Engine/SaveLoad.h"

#include "GUI/ProgramGui.h"
#include "GUI/Toolkit/Gui.h"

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
        page()->grid()->setRowStretch(0, 1);
        page()->grid()->setColumnStretch(0, 1);
        page()->addChild(&_viewPanel, 0, 0);
        _viewPanel.setFrameStyle(VIEW_FRAME_STONE);
    }
    takeEscape();
    _quickLoad.setActions({INPUT_ACTION_QUICK_LOAD});
    _quickLoad.activated().connect(this, &MenuScreen::quickLoad);
}

MenuScreen::~MenuScreen() = default;

void MenuScreen::escape() {
    showGameMenu();
}

void MenuScreen::leaveMenu(const std::function<void()> &action) {
    action();
    pGUIWindow_CurrentMenu = nullptr;
}

void MenuScreen::quickLoad() {
    if (quickLoadGame())
        pGUIWindow_CurrentMenu = nullptr;
}

std::shared_ptr<GraphicsImage> MenuScreen::sliderThumb(int level) {
    assert(level >= 0 && level <= 9);
    return assets->getIcon(fmt::format("convol{}0", (level + 1) % 10));
}
